// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MbtilesWriter.h"

#include "Http.h"

#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>
#include <zlib.h>

namespace TerraGlide {

namespace {
void run(QSqlQuery& query, bool ok)
{
    if (!ok)
        throw MapError(QStringLiteral("cannot write the map file: %1").arg(query.lastError().text()),
                       MapError::Kind::Disk);
}
} // namespace

MbtilesWriter::MbtilesWriter(const QString& file, const QHash<QString, QString>& metadata)
    : m_connection(QUuid::createUuid().toString())
{
    QFile::remove(file);
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    database.setDatabaseName(file);
    if (!database.open())
        throw MapError(QStringLiteral("cannot write %1").arg(file), MapError::Kind::Disk);
    QSqlQuery query(database);
    for (const char* sql :
         {"PRAGMA journal_mode = OFF", "PRAGMA synchronous = OFF",
          "CREATE TABLE metadata (name TEXT PRIMARY KEY, value TEXT)",
          "CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB)",
          "BEGIN"})
        run(query, query.exec(QString::fromLatin1(sql)));
    for (auto it = metadata.begin(); it != metadata.end(); ++it) {
        query.prepare(QStringLiteral("INSERT INTO metadata VALUES (?, ?)"));
        query.addBindValue(it.key());
        query.addBindValue(it.value());
        run(query, query.exec());
    }
}

MbtilesWriter::~MbtilesWriter()
{
    QSqlDatabase::database(m_connection, false).close();
    QSqlDatabase::removeDatabase(m_connection);
}

void MbtilesWriter::add(const TileId& tile, const QByteArray& gzipped)
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare(QStringLiteral("INSERT INTO tiles VALUES (?, ?, ?, ?)"));
    query.addBindValue(tile.zoom);
    query.addBindValue(tile.x);
    query.addBindValue((1 << tile.zoom) - 1 - tile.y); // rows count from the south
    query.addBindValue(gzipped);
    run(query, query.exec());
}

void MbtilesWriter::finish()
{
    QSqlQuery query(QSqlDatabase::database(m_connection));
    run(query, query.exec(QStringLiteral(
                   "CREATE UNIQUE INDEX tile_index ON tiles (zoom_level, tile_column, tile_row)")));
    run(query, query.exec(QStringLiteral("COMMIT")));
}

QByteArray gzip(const QByteArray& data)
{
    constexpr int GzipFormat = 16;
    z_stream stream{};
    if (deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, MAX_WBITS + GzipFormat, 8,
                     Z_DEFAULT_STRATEGY) != Z_OK)
        throw MapError(QStringLiteral("zlib does not work"));
    QByteArray result(static_cast<qsizetype>(deflateBound(&stream, static_cast<uLong>(data.size()))),
                      Qt::Uninitialized);
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.constData()));
    stream.avail_in = static_cast<uInt>(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(result.data());
    stream.avail_out = static_cast<uInt>(result.size());
    deflate(&stream, Z_FINISH);
    result.truncate(static_cast<qsizetype>(stream.total_out));
    deflateEnd(&stream);
    return result;
}

} // namespace TerraGlide
