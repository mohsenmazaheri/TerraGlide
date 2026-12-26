// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/PlaceFinder.h"

#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/SearchText.h"
#include "terraglide/tiles/VectorTile.h"
#include "terraglide/tiles/WebMercator.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <QHash>
#include <QLineF>

namespace TerraGlide {

namespace {

using Category = PlaceFinder::Category;

constexpr double DistrictRangeM = 900.0; ///< the map only has middle points: farther away it is a guess
constexpr qsizetype ShortestSound = 3;
constexpr double SameSound = 56.0; ///< score of a name that sounds the same in another script

/// One street is cut into many pieces, one shop is on two tiles: pieces this close together are one place.
constexpr double SameMainStreetM = 1500.0;
constexpr double SameStreetM = 450.0;
constexpr double SamePlaceM = 200.0;

Category categoryOf(const QString& kind)
{
    static const QHash<QString, Category> table = [] {
        QHash<QString, Category> result;
        const auto add = [&result](Category category, std::initializer_list<const char*> kinds) {
            for (const char* name : kinds)
                result.insert(QLatin1String(name), category);
        };
        add(Category::Sight,
            {"attraction", "monument", "memorial", "viewpoint", "artwork", "castle", "ruins",
             "archaeological_site", "theme_park", "zoo", "tower", "fountain", "aquarium", "fort"});
        add(Category::Park,
            {"park", "garden", "nature_reserve", "forest", "playground", "recreation_ground", "wood"});
        add(Category::Station, {"station", "bus_stop", "stop", "aerodrome", "bus_station", "subway_entrance",
                                "halt", "tram_stop", "ferry_terminal", "terminal", "taxi", "platform"});
        add(Category::Culture,
            {"museum", "theatre", "cinema", "library", "arts_centre", "gallery", "community_centre"});
        add(Category::Education, {"school", "university", "college", "kindergarten", "language_school"});
        add(Category::Health, {"hospital", "clinic", "doctors", "dentist", "pharmacy", "laboratory"});
        add(Category::Hotel, {"hotel", "hostel", "guest_house", "motel", "apartment", "chalet"});
        add(Category::Food, {"restaurant", "cafe", "fast_food", "bar", "pub", "food_court", "ice_cream"});
        add(Category::Shop, {"supermarket",   "convenience", "mall",        "department_store",
                             "marketplace",   "bakery",      "clothes",     "greengrocer",
                             "books",         "furniture",   "electronics", "hardware",
                             "jewelry",       "shoes",       "car",         "car_parts",
                             "confectionery", "butcher",     "florist",     "mobile_phone",
                             "computer",      "beauty",      "hairdresser", "cosmetics",
                             "gift",          "houseware",   "optician",    "toys",
                             "handicraft"});
        add(Category::Worship, {"place_of_worship", "monastery"});
        add(Category::Sport, {"stadium", "sports_centre", "pitch", "fitness_centre", "swimming_pool",
                              "golf_course", "horse_riding", "track", "ice_rink"});
        add(Category::Office,
            {"administrative", "townhall", "embassy", "police", "post_office", "bank", "courthouse",
             "fire_station", "government", "company", "commercial", "industrial", "military"});
        add(Category::Housing, {"residential", "apartments"});
        return result;
    }();
    return table.value(kind, Category::Other);
}

/// See PlaceFinder::Entry::weight.
double weightOf(Category category)
{
    switch (category) {
    case Category::City:
        return 14.0;
    case Category::Sight:
        return 13.0;
    case Category::District:
        return 12.0;
    case Category::Peak:
    case Category::Park:
        return 10.0;
    case Category::Culture:
    case Category::Street:
        return 8.0;
    case Category::Water:
    case Category::Station:
    case Category::Education:
    case Category::Health:
    case Category::Sport:
    case Category::Worship:
        return 6.0;
    case Category::Hotel:
    case Category::Office:
    case Category::Housing:
        return 4.0;
    case Category::Food:
    case Category::Shop:
        return 3.0;
    case Category::Other:
        break;
    }
    return 1.0;
}

struct Piece
{
    Place place;
    Category category;
    double reachM; ///< pieces with the same name this close belong together
};

std::optional<QPointF> middleOf(const TileFeature& feature)
{
    if (feature.parts.isEmpty() || feature.type == GeometryType::Polygon)
        return std::nullopt;
    if (feature.type == GeometryType::Point)
        return feature.parts.first().isEmpty() ? std::nullopt : std::optional(feature.parts.first().first());
    double longest = -1.0;
    QPointF middle;
    for (const QPolygonF& line : feature.parts) {
        double length = 0.0;
        for (qsizetype i = 1; i < line.size(); ++i)
            length += QLineF(line[i - 1], line[i]).length();
        if (length <= longest || line.size() < 2)
            continue;
        longest = length;
        double left = length / 2.0;
        for (qsizetype i = 1; i < line.size(); ++i) {
            const QLineF step(line[i - 1], line[i]);
            if (step.length() >= left && step.length() > 0.0) {
                middle = step.pointAt(left / step.length());
                break;
            }
            left -= step.length();
        }
    }
    return longest > 0.0 ? std::optional(middle) : std::nullopt;
}

std::optional<Piece> pieceFrom(const TileFeature& feature, const QString& layer)
{
    Piece piece{{}, Category::Other, SamePlaceM};
    piece.place.name = LocalizedName::fromTags(feature.tags);
    if (piece.place.name.isEmpty())
        return std::nullopt;
    const QString kind = feature.tag("kind");
    if (layer == QLatin1String("roads")) {
        piece.category = Category::Street;
        const bool main = kind == QLatin1String("major_road") || kind == QLatin1String("highway");
        piece.reachM = main ? SameMainStreetM : SameStreetM;
    } else if (layer == QLatin1String("water")) {
        piece.category = Category::Water;
        piece.reachM = SameMainStreetM;
    } else {
        if (kind == QLatin1String("peak") || kind == QLatin1String("tree"))
            return std::nullopt; // peaks come with the districts
        piece.category = categoryOf(kind);
        if (piece.category == Category::Station || piece.category == Category::Park)
            piece.reachM = SameStreetM;
    }
    return piece;
}

double metresBetween(const GeoPoint& a, const GeoPoint& b)
{
    constexpr double PerDegree = 111320.0;
    const double north = (a.latitudeDeg - b.latitudeDeg) * PerDegree;
    const double east =
        (a.longitudeDeg - b.longitudeDeg) * PerDegree * std::cos(a.latitudeDeg * 0.017453292519943);
    return std::hypot(north, east);
}

struct Joined
{
    Place place;
    qsizetype pieces = 1;
};

/// Joins pieces that touch or nearly touch, also over several others in between. The result lies on the piece
/// nearest to the middle of them all.
QList<Joined> joined(const QList<Piece>& pieces)
{
    QList<Joined> result;
    QList<bool> used(pieces.size(), false);
    for (qsizetype first = 0; first < pieces.size(); ++first) {
        if (used[first])
            continue;
        used[first] = true;
        QList<qsizetype> group{first};
        for (qsizetype g = 0; g < group.size(); ++g) {
            const Piece& from = pieces[group[g]];
            for (qsizetype i = first + 1; i < pieces.size(); ++i) {
                if (!used[i] && metresBetween(from.place.position, pieces[i].place.position) <
                                    std::max(from.reachM, pieces[i].reachM)) {
                    used[i] = true;
                    group.append(i);
                }
            }
        }
        GeoPoint middle{0.0, 0.0, 0.0};
        LocalizedName name = pieces[first].place.name;
        for (const qsizetype i : std::as_const(group)) {
            middle.latitudeDeg += pieces[i].place.position.latitudeDeg / static_cast<double>(group.size());
            middle.longitudeDeg += pieces[i].place.position.longitudeDeg / static_cast<double>(group.size());
            name.byCode.insert(pieces[i].place.name.byCode);
        }
        const auto nearest = std::min_element(group.begin(), group.end(), [&](qsizetype a, qsizetype b) {
            return metresBetween(pieces[a].place.position, middle) <
                   metresBetween(pieces[b].place.position, middle);
        });
        Place place = pieces[*nearest].place;
        place.name = name;
        result.append({place, group.size()});
    }
    return result;
}

/// 0 = no match. `text` is one name, `query` what was typed, both as searchText().
double textScore(const QString& text, const QString& query, const QStringList& words)
{
    if (text == query)
        return 100.0;
    const auto startsWord = [&text](const QString& part) {
        for (qsizetype at = text.indexOf(part); at >= 0; at = text.indexOf(part, at + 1)) {
            if (at == 0 || text[at - 1] == u' ')
                return true;
        }
        return false;
    };
    const double extra = std::min(12.0, static_cast<double>(text.size() - query.size()) / 2.0);
    if (text.startsWith(query))
        return 88.0 - extra;
    if (startsWord(query))
        return 74.0 - extra;
    if (words.size() > 1 && std::all_of(words.begin(), words.end(), startsWord))
        return 64.0 - extra;
    if (query.size() >= 3 && text.contains(query))
        return 40.0 - extra;
    if (query.size() >= 4) { // "miladtower", "نیاوران" with other spaces
        QString text1 = text;
        QString query1 = query;
        if (text1.remove(u' ').contains(query1.remove(u' ')))
            return 38.0 - extra;
    }
    return 0.0;
}

double soundScore(const QString& sounds, const QString& query, const QStringList& words)
{
    if (sounds.isEmpty())
        return 0.0;
    if (sounds == query)
        return SameSound;
    const double extra = std::min(12.0, static_cast<double>(sounds.size() - query.size()));
    if (sounds.startsWith(query))
        return 40.0 - extra;
    const QString padded = u' ' + sounds;
    const bool all = std::all_of(words.begin(), words.end(),
                                 [&padded](const QString& word) { return padded.contains(u' ' + word); });
    return all ? 32.0 - extra : 0.0;
}

} // namespace

void PlaceFinder::add(const Place& place, Category category, double weight)
{
    Entry entry{place, category, {}, {}, {}, weight};
    const auto name = [&entry](const QString& text) {
        const QString plain = searchText(text);
        if (plain.isEmpty() || entry.texts.contains(plain))
            return;
        entry.texts.append(plain);
        if (const QString core = withoutKindWords(plain).remove(u' ');
            !core.isEmpty() && !entry.cores.contains(core))
            entry.cores.append(core);
        if (const QString sounds = soundsOf(plain); !entry.sounds.contains(sounds))
            entry.sounds.append(sounds);
    };
    name(place.name.local);
    for (const QString& translated : place.name.byCode)
        name(translated);
    if (!entry.texts.isEmpty())
        m_entries.append(entry);
}

std::shared_ptr<const PlaceFinder> PlaceFinder::read(const QString& file, const GeoBounds& bounds)
{
    auto finder = std::make_shared<PlaceFinder>();
    MbtilesReader tiles;
    if (!tiles.open(file))
        return finder;
    for (const Place& place : PlaceIndex::read(tiles)) {
        if (!bounds.contains(place.position))
            continue;
        const bool district = place.kind == Place::Kind::District;
        const Category category = place.kind == Place::Kind::Peak ? Category::Peak
                                  : district                      ? Category::District
                                                                  : Category::City;
        finder->add(place, category, weightOf(category));
        if (district || place.kind == Place::Kind::Town)
            finder->m_districts.append(place);
    }

    QHash<QString, QList<Piece>> byName;
    QStringList order; // a hash has a different order in every run
    const int zoom = tiles.maximumZoom();
    const double count = std::exp2(zoom);
    tiles.forEachTile(zoom, [&](int x, int y, const QByteArray& data) {
        const auto tile =
            VectorTile::decode(MbtilesReader::gunzip(data),
                               {QStringLiteral("pois"), QStringLiteral("roads"), QStringLiteral("water")});
        if (!tile)
            return;
        for (const TileLayer& layer : tile->layers()) {
            for (const TileFeature& feature : layer.features) {
                auto piece = pieceFrom(feature, layer.name);
                if (!piece)
                    continue;
                const auto at = middleOf(feature);
                if (!at || at->x() < 0.0 || at->x() >= 1.0 || at->y() < 0.0 || at->y() >= 1.0)
                    continue; // the neighbouring tile has it too
                piece->place.position = WebMercator::fromWorld((*at + QPointF(x, y)) / count);
                if (!bounds.contains(piece->place.position))
                    continue;
                const LocalizedName& name = piece->place.name;
                const QString key = QString::number(static_cast<int>(piece->category)) + u'|' +
                                    (name.local.isEmpty() ? name.text(QStringLiteral("en")) : name.local);
                auto found = byName.find(key);
                if (found == byName.end()) {
                    order.append(key);
                    found = byName.insert(key, {});
                }
                found->append(*piece);
            }
        }
    });
    for (const QString& key : std::as_const(order)) {
        const QList<Piece>& pieces = byName[key];
        const Category category = pieces.first().category;
        for (const Joined& one : joined(pieces)) {
            // The long avenue rather than one of the alleys that are named after it.
            const double length =
                category == Category::Street ? std::min(5.0, std::log2(one.pieces) * 0.8) : 0.0;
            finder->add(one.place, category, weightOf(category) + length);
        }
    }
    return finder;
}

QList<PlaceFinder::Entry> PlaceFinder::find(const QString& text, const GeoPoint& near, qsizetype most) const
{
    const QString query = searchText(text);
    if (query.isEmpty())
        return {};
    const QStringList words = query.split(u' ');
    const QString compact = QString(query).remove(u' ');
    const QString sounds = soundsOf(query);
    const QStringList soundWords = sounds.split(u' ', Qt::SkipEmptyParts);

    QList<std::pair<double, qsizetype>> hits;
    QList<std::pair<double, qsizetype>> alike; // only sounds similar
    bool anyWritten = false;
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        const Entry& entry = m_entries[i];
        double score = 0.0;
        for (const QString& name : entry.texts)
            score = std::max(score, textScore(name, query, words));
        if (score < 99.0 && entry.cores.contains(compact))
            score = 99.0; // "azadi" means the tower as much as the park that is just called "Azadi"
        const bool written = score > 0.0;
        if (score < SameSound && sounds.size() >= ShortestSound) {
            for (const QString& name : entry.sounds)
                score = std::max(score, soundScore(name, sounds, soundWords));
        }
        if (score <= 0.0)
            continue;
        anyWritten |= written;
        const double order =
            score + entry.weight - std::min(5.0, metresBetween(near, entry.place.position) / 3000.0);
        (written || score >= SameSound ? hits : alike).append({order, i});
    }
    if (!anyWritten)
        hits += alike; // the name is in another script; otherwise they are no company for real matches
    const auto better = [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    };
    const qsizetype count = std::min(most * 4, hits.size());
    std::partial_sort(hits.begin(), hits.begin() + count, hits.end(), better);
    QList<Entry> result;
    for (qsizetype i = 0; i < count && result.size() < most; ++i) {
        const Entry& entry = m_entries[hits[i].second];
        const bool repeated = std::any_of(result.begin(), result.end(), [&entry](const Entry& other) {
            const double distance = metresBetween(entry.place.position, other.place.position);
            return distance < (entry.category == other.category ? 300.0 : 80.0) &&
                   std::any_of(
                       entry.cores.begin(), entry.cores.end(),
                       [&other](const QString& core) { return other.cores.contains(core); });
        });
        if (!repeated)
            result.append(entry);
    }
    return result;
}

const Place* PlaceFinder::districtAt(const GeoPoint& point) const
{
    const Place* nearest = nullptr;
    double best = DistrictRangeM;
    for (const Place& place : m_districts) {
        if (const double distance = metresBetween(place.position, point); distance < best) {
            best = distance;
            nearest = &place;
        }
    }
    return nearest;
}

} // namespace TerraGlide
