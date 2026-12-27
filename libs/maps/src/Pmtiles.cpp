// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "Pmtiles.h"

#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <cmath>
#include <QMap>
#include <QtEndian>
#include <utility>

namespace TerraGlide::Pmtiles {

namespace {

constexpr int Gzip = 2;
constexpr int VectorTiles = 1;
constexpr int DeepestDirectory = 4;

/// Reads the numbers of a directory; `ok` turns false at the end of damaged data.
class Numbers
{
public:
    explicit Numbers(const QByteArray& data) : m_data(data) {}
    quint64 next()
    {
        quint64 value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (m_at >= m_data.size())
                break;
            const auto byte = static_cast<quint8>(m_data[m_at++]);
            value |= static_cast<quint64>(byte & 0x7FU) << shift;
            if (byte < 0x80U)
                return value;
        }
        m_ok = false;
        return 0;
    }
    [[nodiscard]] bool ok() const { return m_ok; }

private:
    const QByteArray& m_data;
    qsizetype m_at = 0;
    bool m_ok = true;
};

} // namespace

std::optional<Header> Header::read(const QByteArray& data)
{
    if (data.size() < static_cast<qsizetype>(Size) || !data.startsWith("PMTiles") || data[7] != 3 ||
        data[99] != VectorTiles)
        return std::nullopt;
    const auto number = [&data](qsizetype at) { return qFromLittleEndian<quint64>(data.constData() + at); };
    Header header;
    header.rootOffset = number(8);
    header.rootLength = number(16);
    header.leavesOffset = number(40);
    header.dataOffset = number(56);
    header.gzippedDirectories = data[97] == Gzip;
    header.gzippedTiles = data[98] == Gzip;
    header.minimumZoom = data[100];
    header.maximumZoom = data[101];
    return header;
}

QList<Entry> readDirectory(const QByteArray& data)
{
    Numbers numbers(data);
    const quint64 count = numbers.next();
    if (!numbers.ok() || count > static_cast<quint64>(data.size()))
        return {};
    QList<Entry> entries(static_cast<qsizetype>(count));
    quint64 id = 0;
    for (Entry& entry : entries)
        entry.tileId = id += numbers.next();
    for (Entry& entry : entries)
        entry.runLength = numbers.next();
    for (Entry& entry : entries)
        entry.length = numbers.next();
    quint64 end = 0;
    for (Entry& entry : entries) {
        const quint64 offset = numbers.next();
        entry.offset = offset == 0 ? end : offset - 1; // 0: right after the one before
        end = entry.offset + entry.length;
    }
    return numbers.ok() ? entries : QList<Entry>();
}

const Entry* find(const QList<Entry>& directory, quint64 tileId)
{
    const auto after = std::upper_bound(directory.begin(), directory.end(), tileId,
                                        [](quint64 id, const Entry& entry) { return id < entry.tileId; });
    if (after == directory.begin())
        return nullptr;
    const Entry& entry = *std::prev(after);
    return entry.runLength == 0 || tileId - entry.tileId < entry.runLength ? &entry : nullptr;
}

quint64 idOf(const TileId& tile)
{
    quint64 id = 0;
    for (int zoom = 0; zoom < tile.zoom; ++zoom)
        id += quint64{1} << (2 * zoom);
    auto x = static_cast<quint64>(tile.x);
    auto y = static_cast<quint64>(tile.y);
    for (quint64 side = (quint64{1} << tile.zoom) / 2; side > 0; side /= 2) {
        const bool right = (x & side) != 0;
        const bool below = (y & side) != 0;
        id += side * side * ((right ? 3U : 0U) ^ (below ? 1U : 0U));
        if (!below) { // turn the quarter so that the curve continues
            if (right) {
                x = side - 1 - (x & (side - 1));
                y = side - 1 - (y & (side - 1));
            }
            std::swap(x, y);
        }
        x &= side - 1;
        y &= side - 1;
    }
    return id;
}

QList<Located> locate(const Header& header, const GeoBounds& bounds, int maximumZoom, const Fetch& fetch)
{
    using Wanted = QList<std::pair<quint64, TileId>>;
    const QPointF topLeft = WebMercator::toWorld(bounds.north, bounds.west);
    const QPointF bottomRight = WebMercator::toWorld(bounds.south, bounds.east);
    Wanted all;
    for (int zoom = header.minimumZoom; zoom <= std::min(maximumZoom, header.maximumZoom); ++zoom) {
        const int count = 1 << zoom;
        const auto index = [count](double world) {
            return std::clamp(static_cast<int>(std::floor(world * count)), 0, count - 1);
        };
        for (int x = index(topLeft.x()); x <= index(bottomRight.x()); ++x) {
            for (int y = index(topLeft.y()); y <= index(bottomRight.y()); ++y)
                all.append({idOf({zoom, x, y}), {zoom, x, y}});
        }
    }

    QList<Located> result;
    QMap<std::pair<quint64, quint64>, Wanted> directories{{{header.rootOffset, header.rootLength}, all}};
    for (int depth = 0; depth < DeepestDirectory && !directories.isEmpty(); ++depth) {
        QList<Part> parts;
        for (auto it = directories.keyBegin(); it != directories.keyEnd(); ++it)
            parts.append({it->first, it->second});
        const QList<QByteArray> contents = fetch(parts);
        QMap<std::pair<quint64, quint64>, Wanted> deeper;
        qsizetype at = 0;
        for (const Wanted& wanted : std::as_const(directories)) {
            const QByteArray& content = contents[at++];
            const QList<Entry> directory =
                readDirectory(header.gzippedDirectories ? MbtilesReader::gunzip(content) : content);
            for (const auto& [id, tile] : wanted) {
                const Entry* entry = find(directory, id);
                if (!entry)
                    continue;
                if (entry->runLength == 0)
                    deeper[{header.leavesOffset + entry->offset, entry->length}].append({id, tile});
                else
                    result.append({tile, header.dataOffset + entry->offset, entry->length});
            }
        }
        directories = deeper;
    }
    std::sort(result.begin(), result.end(),
              [](const Located& a, const Located& b) { return a.offset < b.offset; });
    return result;
}

} // namespace TerraGlide::Pmtiles
