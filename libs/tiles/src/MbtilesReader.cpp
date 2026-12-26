// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/MbtilesReader.h"

#include <QFileInfo>
#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>

#include <zlib.h>

namespace TerraGlide {

MbtilesReader::MbtilesReader() : m_connection(QUuid::createUuid().toString()) {}

MbtilesReader::~MbtilesReader()
{
    close();
}

void MbtilesReader::close()
{
    m_open = false;
    m_bounds.reset();
    if (QSqlDatabase::contains(m_connection))
        QSqlDatabase::removeDatabase(m_connection);
}

bool MbtilesReader::open(const QString& file)
{
    close();
    m_error.clear();
    if (!QFileInfo(file).isFile()) { // SQLite would create an empty database
        m_error = QStringLiteral("no such file: %1").arg(file);
        return false;
    }

    QHash<QString, QString> metadata;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
        db.setDatabaseName(file);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!db.open()) {
            m_error = db.lastError().text();
        } else {
            QSqlQuery query(db);
            if (query.exec(QStringLiteral("SELECT name, value FROM metadata"))) {
                while (query.next())
                    metadata.insert(query.value(0).toString(), query.value(1).toString());
            } else {
                m_error = query.lastError().text();
            }
        }
    }
    if (m_error.isEmpty() && metadata.value(QStringLiteral("format")) != QLatin1String("pbf"))
        m_error = QStringLiteral("not a vector-tile MBTiles file");
    if (!m_error.isEmpty()) {
        const QString error = m_error;
        close();
        m_error = error;
        return false;
    }

    m_minimumZoom = metadata.value(QStringLiteral("minzoom"), QStringLiteral("0")).toInt();
    m_maximumZoom = metadata.value(QStringLiteral("maxzoom"), QStringLiteral("14")).toInt();
    const QStringList edges = metadata.value(QStringLiteral("bounds")).split(QLatin1Char(','));
    if (edges.size() == 4) {
        const GeoBounds bounds{edges[0].toDouble(), edges[1].toDouble(), edges[2].toDouble(), edges[3].toDouble()};
        if (bounds.isValid())
            m_bounds = bounds;
    }
    m_open = true;
    return true;
}

QByteArray MbtilesReader::tile(int zoom, int x, int y) const
{
    if (!m_open || zoom < 0 || zoom > 30)
        return {};
    QSqlQuery query(QSqlDatabase::database(m_connection, false));
    query.setForwardOnly(true);
    query.prepare(QStringLiteral(
        "SELECT tile_data FROM tiles WHERE zoom_level = ? AND tile_column = ? AND tile_row = ?"));
    query.addBindValue(zoom);
    query.addBindValue(x);
    query.addBindValue((1 << zoom) - 1 - y); // MBTiles counts rows from the south
    if (!query.exec() || !query.next())
        return {};
    return gunzip(query.value(0).toByteArray());
}

void MbtilesReader::forEachTile(int zoom, const std::function<void(int, int, const QByteArray&)>& handler) const
{
    if (!m_open || zoom < 0 || zoom > 30)
        return;
    QSqlQuery query(QSqlDatabase::database(m_connection, false));
    query.setForwardOnly(true);
    query.prepare(QStringLiteral("SELECT tile_column, tile_row, tile_data FROM tiles WHERE zoom_level = ?"));
    query.addBindValue(zoom);
    if (!query.exec())
        return;
    while (query.next())
        handler(query.value(0).toInt(), (1 << zoom) - 1 - query.value(1).toInt(), query.value(2).toByteArray());
}

QByteArray MbtilesReader::gunzip(const QByteArray& data)
{
    if (data.size() < 2 || static_cast<uchar>(data[0]) != 0x1F || static_cast<uchar>(data[1]) != 0x8B)
        return data;

    z_stream stream{};
    if (inflateInit2(&stream, 15 + 16) != Z_OK) // 16: expect a gzip header
        return {};
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.constData()));
    stream.avail_in = static_cast<uInt>(data.size());

    QByteArray result;
    int status = Z_OK;
    while (status == Z_OK) {
        const qsizetype used = result.size();
        result.resize(used + std::max<qsizetype>(data.size() * 3, 16384));
        stream.next_out = reinterpret_cast<Bytef*>(result.data() + used);
        stream.avail_out = static_cast<uInt>(result.size() - used);
        status = inflate(&stream, Z_NO_FLUSH);
        result.resize(result.size() - static_cast<qsizetype>(stream.avail_out));
    }
    inflateEnd(&stream);
    return status == Z_STREAM_END ? result : QByteArray();
}

} // namespace TerraGlide
