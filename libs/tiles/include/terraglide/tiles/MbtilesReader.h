// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"

#include <QByteArray>
#include <QString>

#include <functional>
#include <optional>

namespace TerraGlide {

/// Read-only access to an MBTiles file (SQLite). Use it from the thread that opened it.
class MbtilesReader
{
public:
    MbtilesReader();
    ~MbtilesReader();
    MbtilesReader(const MbtilesReader&) = delete;
    MbtilesReader& operator=(const MbtilesReader&) = delete;

    /// Opens a file with vector tiles; false (see error()) when it is missing or not an MBTiles file.
    bool open(const QString& file);
    [[nodiscard]] bool isOpen() const { return m_open; }
    [[nodiscard]] const QString& error() const { return m_error; }

    [[nodiscard]] int minimumZoom() const { return m_minimumZoom; }
    [[nodiscard]] int maximumZoom() const { return m_maximumZoom; }
    [[nodiscard]] const std::optional<GeoBounds>& bounds() const { return m_bounds; }

    /// The uncompressed tile in XYZ numbering (y from the north); empty when the file has none.
    [[nodiscard]] QByteArray tile(int zoom, int x, int y) const;

    /// Hands over every tile of a zoom level as stored (usually gzip data), in XYZ numbering.
    void forEachTile(int zoom, const std::function<void(int x, int y, const QByteArray& data)>& handler) const;

    /// Unpacks gzip data; returns the input unchanged when it is not gzip, empty when it is damaged.
    static QByteArray gunzip(const QByteArray& data);

private:
    void close();

    QString m_connection;
    QString m_error;
    std::optional<GeoBounds> m_bounds;
    int m_minimumZoom = 0;
    int m_maximumZoom = 0;
    bool m_open = false;
};

} // namespace TerraGlide
