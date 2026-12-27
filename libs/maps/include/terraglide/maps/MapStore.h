// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"

#include <optional>
#include <QList>
#include <QString>

namespace TerraGlide {

struct InstalledMap
{
    QString id; ///< the name of its folder
    DataCatalog catalog;
    qint64 bytes = 0;
};

/// The maps the user has downloaded: one folder per map with its files and a catalog.json.
class MapStore
{
public:
    explicit MapStore(const QString& root);
    /// TG_MAPS_DIR, or the folder for the program's data in the user's profile.
    static QString defaultRoot();

    [[nodiscard]] const QString& root() const { return m_root; }
    [[nodiscard]] QList<InstalledMap> maps() const; ///< by age, oldest first
    [[nodiscard]] QString folder(const QString& id) const;

    /// Deletes a downloaded map. False when some of its files are still in use: the map is gone from the
    /// list then, and tidy() deletes the rest later.
    bool remove(const QString& id);
    /// Deletes what removed maps and interrupted downloads left behind.
    void tidy();

    /// A free name for a new map, e.g. "isfahan" or "isfahan-2".
    [[nodiscard]] QString newId(const QString& englishName) const;
    /// The folder in which a map is built. finish() makes it a map.
    [[nodiscard]] QString workFolder(const QString& id) const;
    [[nodiscard]] bool finish(const QString& id);

    [[nodiscard]] qint64 freeBytes() const; ///< on the disk of the maps
    [[nodiscard]] static qint64 sizeOf(const QString& folder);

private:
    QString m_root;
};

} // namespace TerraGlide
