// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/tiles/TileId.h"

#include <QByteArray>
#include <QHash>
#include <QString>

namespace TerraGlide {

/// Creates an MBTiles file (SQLite) with gzipped vector tiles. Throws MapError when it cannot write.
class MbtilesWriter
{
public:
    MbtilesWriter(const QString& file, const QHash<QString, QString>& metadata);
    ~MbtilesWriter();
    MbtilesWriter(const MbtilesWriter&) = delete;
    MbtilesWriter& operator=(const MbtilesWriter&) = delete;

    void add(const TileId& tile, const QByteArray& gzipped);
    void finish();

private:
    QString m_connection;
};

[[nodiscard]] QByteArray gzip(const QByteArray& data);

} // namespace TerraGlide
