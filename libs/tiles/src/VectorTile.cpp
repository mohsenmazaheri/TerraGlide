// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/VectorTile.h"

#include <bit>
#include <cstdint>
#include <cstring>

namespace TerraGlide {

namespace {

/// Minimal protobuf wire-format reader over a byte range. After any malformed input ok() is false and
/// every further read returns nothing.
class Reader
{
public:
    Reader(const char* data, qsizetype size) : m_at(data), m_end(data + size) {}

    [[nodiscard]] bool ok() const { return m_ok; }
    [[nodiscard]] bool atEnd() const { return !m_ok || m_at >= m_end; }

    std::uint64_t varint()
    {
        std::uint64_t value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (m_at >= m_end)
                return fail();
            const auto byte = static_cast<std::uint8_t>(*m_at++);
            value |= static_cast<std::uint64_t>(byte & 0x7F) << shift;
            if ((byte & 0x80) == 0)
                return value;
        }
        return fail();
    }

    /// Reads the next field header.
    bool next(std::uint32_t& field, std::uint32_t& wire)
    {
        if (atEnd())
            return false;
        const std::uint64_t key = varint();
        field = static_cast<std::uint32_t>(key >> 3);
        wire = static_cast<std::uint32_t>(key & 7);
        return m_ok;
    }

    Reader message()
    {
        const std::uint64_t size = varint();
        if (!m_ok || size > static_cast<std::uint64_t>(m_end - m_at)) {
            fail();
            return {m_end, 0};
        }
        const char* start = m_at;
        m_at += size;
        return {start, static_cast<qsizetype>(size)};
    }

    QString string()
    {
        const Reader bytes = message();
        return QString::fromUtf8(bytes.m_at, bytes.m_end - bytes.m_at);
    }

    template <typename T> T fixed()
    {
        T value{};
        if (m_end - m_at < static_cast<qsizetype>(sizeof(T))) {
            fail();
            return value;
        }
        std::memcpy(&value, m_at, sizeof(T)); // the wire format and every supported platform are little-endian
        m_at += sizeof(T);
        return value;
    }

    void skip(std::uint32_t wire)
    {
        switch (wire) {
        case 0: varint(); break;
        case 1: fixed<std::uint64_t>(); break;
        case 2: message(); break;
        case 5: fixed<std::uint32_t>(); break;
        default: fail(); break;
        }
    }

private:
    std::uint64_t fail()
    {
        m_ok = false;
        m_at = m_end;
        return 0;
    }

    const char* m_at;
    const char* m_end;
    bool m_ok = true;
};

static_assert(std::endian::native == std::endian::little);

double zigzag(std::uint64_t value)
{
    return static_cast<double>(static_cast<std::int64_t>(value >> 1) ^ -static_cast<std::int64_t>(value & 1));
}

QVariant readValue(Reader reader)
{
    QVariant result;
    std::uint32_t field = 0;
    std::uint32_t wire = 0;
    while (reader.next(field, wire)) {
        switch (field) {
        case 1: result = reader.string(); break;
        case 2: result = static_cast<double>(reader.fixed<float>()); break;
        case 3: result = reader.fixed<double>(); break;
        case 4:
        case 5: result = static_cast<qlonglong>(reader.varint()); break;
        case 6: result = static_cast<qlonglong>(zigzag(reader.varint())); break;
        case 7: result = reader.varint() != 0; break;
        default: reader.skip(wire); break;
        }
    }
    return result;
}

/// Geometry commands: MoveTo (1), LineTo (2), ClosePath (7) with zigzag deltas.
QList<QPolygonF> readGeometry(Reader reader, GeometryType type, double extent, bool& ok)
{
    QList<QPolygonF> parts;
    double x = 0.0;
    double y = 0.0;
    while (!reader.atEnd()) {
        const std::uint64_t command = reader.varint();
        const std::uint64_t id = command & 7;
        const std::uint64_t count = command >> 3;
        if (id == 7) {
            if (!parts.isEmpty() && !parts.last().isEmpty())
                parts.last().append(QPointF(parts.last().first()));
            continue;
        }
        if (id != 1 && id != 2) {
            ok = false;
            return {};
        }
        for (std::uint64_t i = 0; i < count && reader.ok(); ++i) {
            x += zigzag(reader.varint());
            y += zigzag(reader.varint());
            if (id == 1 && (type != GeometryType::Point || parts.isEmpty()))
                parts.append(QPolygonF());
            if (parts.isEmpty()) {
                ok = false;
                return {};
            }
            parts.last().append(QPointF(x / extent, y / extent));
        }
    }
    ok = ok && reader.ok();
    return parts;
}

struct RawFeature
{
    GeometryType type = GeometryType::Unknown;
    std::optional<Reader> tags;
    std::optional<Reader> geometry;
};

bool readLayer(Reader reader, const QStringList& onlyLayers, QList<TileLayer>& out)
{
    TileLayer layer;
    QStringList keys;
    QList<QVariant> values;
    QList<RawFeature> raw;
    double extent = 4096.0;
    std::uint32_t field = 0;
    std::uint32_t wire = 0;
    while (reader.next(field, wire)) {
        switch (field) {
        case 1:
            layer.name = reader.string();
            if (!onlyLayers.isEmpty() && !onlyLayers.contains(layer.name))
                return true;
            break;
        case 2: {
            Reader feature = reader.message();
            RawFeature item;
            std::uint32_t f = 0;
            std::uint32_t t = 0;
            while (feature.next(f, t)) {
                if (f == 2)
                    item.tags = feature.message();
                else if (f == 3) {
                    const std::uint64_t type = feature.varint();
                    item.type = type <= 3 ? static_cast<GeometryType>(type) : GeometryType::Unknown;
                } else if (f == 4)
                    item.geometry = feature.message();
                else
                    feature.skip(t);
            }
            if (!feature.ok())
                return false;
            raw.append(item);
            break;
        }
        case 3: keys.append(reader.string()); break;
        case 4: values.append(readValue(reader.message())); break;
        case 5: extent = static_cast<double>(reader.varint()); break;
        default: reader.skip(wire); break;
        }
    }
    if (!reader.ok() || extent <= 0.0)
        return false;

    layer.features.reserve(raw.size());
    for (RawFeature& item : raw) { // keys, values and the extent may follow the features in the file
        TileFeature feature;
        feature.type = item.type;
        if (item.tags) {
            while (!item.tags->atEnd()) {
                const auto key = static_cast<qsizetype>(item.tags->varint());
                const auto value = static_cast<qsizetype>(item.tags->varint());
                if (!item.tags->ok() || key < 0 || key >= keys.size() || value < 0 || value >= values.size())
                    return false;
                feature.tags.insert(keys[key], values[value]);
            }
        }
        if (item.geometry) {
            bool ok = true;
            feature.parts = readGeometry(*item.geometry, item.type, extent, ok);
            if (!ok)
                return false;
        }
        layer.features.append(std::move(feature));
    }
    out.append(std::move(layer));
    return true;
}

} // namespace

std::optional<VectorTile> VectorTile::decode(const QByteArray& data, const QStringList& onlyLayers)
{
    VectorTile tile;
    Reader reader(data.constData(), data.size());
    std::uint32_t field = 0;
    std::uint32_t wire = 0;
    while (reader.next(field, wire)) {
        if (field == 3 && wire == 2) {
            if (!readLayer(reader.message(), onlyLayers, tile.m_layers))
                return std::nullopt;
        } else {
            reader.skip(wire);
        }
    }
    if (!reader.ok())
        return std::nullopt;
    return tile;
}

const TileLayer* VectorTile::layer(const QString& name) const
{
    for (const TileLayer& candidate : m_layers) {
        if (candidate.name == name)
            return &candidate;
    }
    return nullptr;
}

} // namespace TerraGlide
