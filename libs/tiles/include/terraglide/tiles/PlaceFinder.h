// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/geocore/GeoBounds.h"
#include "terraglide/tiles/PlaceIndex.h"

#include <memory>
#include <QList>
#include <QString>
#include <QStringList>

namespace TerraGlide {

/// Finds the streets, districts, sights, shops and all other named places of a basemap by name, in any of the
/// three scripts. Reading takes about a second, so do it on a worker thread; after that it never changes.
class PlaceFinder
{
public:
    enum class Category
    {
        City,
        District,
        Peak,
        Sight,
        Park,
        Street,
        Station,
        Culture,
        Education,
        Health,
        Hotel,
        Food,
        Shop,
        Worship,
        Sport,
        Office,
        Housing,
        Water,
        Other,
    };

    struct Entry
    {
        Place place;
        Category category = Category::Other;
        QStringList texts;   ///< all names as searchText()
        QStringList cores;   ///< the same withoutKindWords() and without spaces
        QStringList sounds;  ///< the same as soundsOf()
        double weight = 0.0; ///< how likely people mean this one when several have the same name
    };

    /// Reads the most detailed tiles of an MBTiles file, only places inside `bounds`. An empty finder when it
    /// cannot be read.
    static std::shared_ptr<const PlaceFinder> read(const QString& file,
                                                   const GeoBounds& bounds = {-180.0, -90.0, 180.0, 90.0});

    /// The best matches, best first. Of equally good ones the nearest to `near` comes first.
    [[nodiscard]] QList<Entry> find(const QString& text, const GeoPoint& near, qsizetype most = 8) const;

    /// The district or town around a point; nullptr when none is close.
    [[nodiscard]] const Place* districtAt(const GeoPoint& point) const;

    [[nodiscard]] qsizetype size() const { return m_entries.size(); }

private:
    void add(const Place& place, Category category, double weight);

    QList<Entry> m_entries;
    QList<Place> m_districts;
};

} // namespace TerraGlide
