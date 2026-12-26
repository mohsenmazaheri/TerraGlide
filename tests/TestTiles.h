// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPoint>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>

#include <cstdint>

/// Writes small vector tiles and MBTiles files for tests, so they need no downloaded map.
namespace TestTiles {

inline QByteArray varint(std::uint64_t value)
{
    QByteArray out;
    while (value >= 0x80) {
        out.append(static_cast<char>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    out.append(static_cast<char>(value));
    return out;
}

inline QByteArray field(int number, const QByteArray& bytes)
{
    return varint(static_cast<std::uint64_t>(number) << 3 | 2) + varint(static_cast<std::uint64_t>(bytes.size())) + bytes;
}

inline QByteArray field(int number, std::uint64_t value)
{
    return varint(static_cast<std::uint64_t>(number) << 3) + varint(value);
}

inline std::uint64_t zigzag(int value)
{
    return (static_cast<std::uint64_t>(value) << 1) ^ static_cast<std::uint64_t>(static_cast<std::int64_t>(value) >> 63);
}

struct Feature
{
    int type = 1; ///< 1 point, 2 line, 3 polygon
    QList<QPoint> points; ///< in the 4096 grid
    QList<std::pair<QString, QString>> tags;
};

inline QByteArray layer(const QString& name, const QList<Feature>& features)
{
    QByteArray body = field(15, 2) + field(1, name.toUtf8());
    QByteArray keys;
    QByteArray values;
    std::uint64_t index = 0;
    for (const Feature& feature : features) {
        QByteArray tags;
        for (const auto& [key, value] : feature.tags) {
            keys += field(3, key.toUtf8());
            values += field(4, field(1, value.toUtf8()));
            tags += varint(index) + varint(index);
            ++index;
        }
        QByteArray geometry;
        QPoint at;
        for (qsizetype i = 0; i < feature.points.size(); ++i) {
            if (i == 0)
                geometry += varint(1 | 1 << 3);
            if (i == 1)
                geometry += varint(2 | static_cast<std::uint64_t>(feature.points.size() - 1) << 3);
            const QPoint delta = feature.points[i] - at;
            at = feature.points[i];
            geometry += varint(zigzag(delta.x())) + varint(zigzag(delta.y()));
        }
        if (feature.type == 3)
            geometry += varint(7 | 1 << 3);
        body += field(2, field(2, tags) + field(3, static_cast<std::uint64_t>(feature.type)) + field(4, geometry));
    }
    return field(3, body + keys + values + field(5, 4096));
}

/// Tiles are given in XYZ numbering. `bounds` as "west,south,east,north".
inline bool writeMbtiles(const QString& file, const QString& bounds, int zoom,
                         const QList<std::pair<QPoint, QByteArray>>& tiles, const QString& format = QStringLiteral("pbf"))
{
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("writer"));
        db.setDatabaseName(file);
        ok = db.open();
        QSqlQuery query(db);
        ok = ok && query.exec(QStringLiteral("CREATE TABLE metadata (name TEXT, value TEXT)")) &&
             query.exec(QStringLiteral("CREATE TABLE tiles (zoom_level INT, tile_column INT, tile_row INT, tile_data BLOB)"));
        const QList<std::pair<QString, QString>> metadata{{QStringLiteral("format"), format},
                                                          {QStringLiteral("bounds"), bounds},
                                                          {QStringLiteral("minzoom"), QString::number(zoom)},
                                                          {QStringLiteral("maxzoom"), QString::number(zoom)}};
        for (const auto& [name, value] : metadata) {
            query.prepare(QStringLiteral("INSERT INTO metadata VALUES (?, ?)"));
            query.addBindValue(name);
            query.addBindValue(value);
            ok = ok && query.exec();
        }
        for (const auto& [at, data] : tiles) {
            query.prepare(QStringLiteral("INSERT INTO tiles VALUES (?, ?, ?, ?)"));
            query.addBindValue(zoom);
            query.addBindValue(at.x());
            query.addBindValue((1 << zoom) - 1 - at.y());
            query.addBindValue(data);
            ok = ok && query.exec();
        }
    }
    QSqlDatabase::removeDatabase(QStringLiteral("writer"));
    return ok;
}

} // namespace TestTiles
