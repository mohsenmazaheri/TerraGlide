// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/tiles/TileId.h"

#include <functional>
#include <optional>
#include <QByteArray>
#include <QList>

namespace TerraGlide::Pmtiles {

/// The first bytes of a PMTiles (version 3) archive: https://github.com/protomaps/PMTiles
struct Header
{
    static constexpr quint64 Size = 127;
    quint64 rootOffset = 0;
    quint64 rootLength = 0;
    quint64 leavesOffset = 0;
    quint64 dataOffset = 0;
    bool gzippedDirectories = false;
    bool gzippedTiles = false;
    int minimumZoom = 0;
    int maximumZoom = 0;

    /// nullopt when it is not an archive of vector tiles.
    static std::optional<Header> read(const QByteArray& data);
};

struct Entry
{
    quint64 tileId = 0;
    quint64 offset = 0;
    quint64 length = 0;
    quint64 runLength = 0; ///< 0: the entry points to another directory
};

/// Decodes an uncompressed directory; empty when it is damaged.
QList<Entry> readDirectory(const QByteArray& data);
/// The entry that holds the tile or leads to it.
const Entry* find(const QList<Entry>& directory, quint64 tileId);
/// The position of a tile on the Hilbert curves of all zoom levels.
quint64 idOf(const TileId& tile);

struct Located
{
    TileId tile;
    quint64 offset = 0; ///< in the file
    quint64 length = 0;
};

/// One part of the file, to be downloaded.
struct Part
{
    quint64 offset = 0;
    quint64 length = 0;
};
using Fetch = std::function<QList<QByteArray>(const QList<Part>& parts)>;

/// All tiles of an area up to `maximumZoom`, sorted by their place in the file.
QList<Located> locate(const Header& header, const GeoBounds& bounds, int maximumZoom, const Fetch& fetch);

} // namespace TerraGlide::Pmtiles
