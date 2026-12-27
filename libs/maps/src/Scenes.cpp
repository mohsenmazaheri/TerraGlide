// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "Scenes.h"

#include <algorithm>
#include <QDateTime>
#include <QJsonObject>
#include <vector>

namespace TerraGlide {

namespace {

constexpr int Samples = 14;        // per side of the region and of the city
constexpr double CityWeight = 6.0; // a hole over the city is much worse than one on the horizon
constexpr int MostScenes = 9;
constexpr double WorthIt = 0.004; // of the total weight

// Shares of a cloud-optimised GeoTIFF: full resolution, and its overview with a quarter of it (40 m).
constexpr double FullShare = 0.75;
constexpr double QuarterShare = 0.047;

/// How far apart two dates are in the year: 1 January and 31 December are neighbours.
double daysApart(const QDate& a, const QDate& b)
{
    if (a == b)
        return 0.0;
    const int days = std::abs(a.dayOfYear() - b.dayOfYear());
    return std::min(days, 365 - days) + 5.0;
}

QList<QPointF> grid(const GeoBounds& area)
{
    QList<QPointF> points;
    for (int column = 0; column < Samples; ++column) {
        for (int row = 0; row < Samples; ++row)
            points.append({area.west + (area.east - area.west) * (column + 0.5) / Samples,
                           area.south + (area.north - area.south) * (row + 0.5) / Samples});
    }
    return points;
}

double shareOf(const QRectF& scene, const GeoBounds& area)
{
    const QRectF wanted(area.west, area.south, area.east - area.west, area.north - area.south);
    const QRectF both = scene.intersected(wanted);
    return scene.isEmpty() ? 0.0 : both.width() * both.height() / (scene.width() * scene.height());
}

} // namespace

QList<Scene> scenesFrom(const QJsonArray& features)
{
    QList<Scene> scenes;
    for (const QJsonValue& value : features) {
        const QJsonObject properties = value[QLatin1String("properties")].toObject();
        const QJsonObject image = value[QLatin1String("assets")][QLatin1String("visual")].toObject();
        const QJsonObject geometry = value[QLatin1String("geometry")].toObject();
        Scene scene;
        scene.image = QUrl(image.value(QLatin1String("href")).toString());
        scene.bytes = static_cast<quint64>(image.value(QLatin1String("file:size")).toDouble());
        scene.date =
            QDateTime::fromString(properties.value(QLatin1String("datetime")).toString(), Qt::ISODate).date();
        scene.cloudPercent = properties.value(QLatin1String("eo:cloud_cover")).toDouble(100.0);
        scene.snowPercent = properties.value(QLatin1String("s2:snow_ice_percentage")).toDouble();
        QJsonArray ring = geometry.value(QLatin1String("coordinates")).toArray().at(0).toArray();
        if (geometry.value(QLatin1String("type")).toString() == QLatin1String("MultiPolygon"))
            ring = ring.at(0).toArray();
        for (const QJsonValue& point : std::as_const(ring))
            scene.footprint.append({point.toArray().at(0).toDouble(), point.toArray().at(1).toDouble()});
        if (scene.image.scheme() == QLatin1String("https") && scene.bytes > 0 && scene.footprint.size() >= 4)
            scenes.append(scene);
    }
    return scenes;
}

SceneChoice chooseScenes(const QList<Scene>& scenes, const GeoBounds& city, const GeoBounds& region)
{
    struct Point
    {
        QPointF position;
        double weight = 1.0;
        bool open = true;
    };
    std::vector<Point> points;
    for (const QPointF& position : grid(region))
        points.push_back({position});
    const size_t regionPoints = points.size();
    for (const QPointF& position : grid(city))
        points.push_back({position, CityWeight});

    // Each round takes the image that shows most of what is still open, less the worse its picture is.
    SceneChoice choice;
    const double total = static_cast<double>(regionPoints) * (1.0 + CityWeight);
    while (choice.scenes.size() < MostScenes) {
        const Scene* best = nullptr;
        double bestValue = 0.0;
        double bestGain = 0.0;
        for (const Scene& scene : scenes) {
            const QRectF box = scene.footprint.boundingRect();
            double gain = 0.0;
            for (const Point& point : points) {
                if (point.open && box.contains(point.position) &&
                    scene.footprint.containsPoint(point.position, Qt::OddEvenFill))
                    gain += point.weight;
            }
            // Images of the same day, or at least the same season, match in colour and shadows.
            const double likeness =
                choice.scenes.isEmpty()
                    ? 1.0
                    : 1.0 / (1.0 + daysApart(choice.scenes.constFirst().date, scene.date) / 90.0);
            const double value =
                gain * likeness / (1.0 + scene.cloudPercent * 0.25 + scene.snowPercent * 0.08);
            if (value > bestValue) {
                best = &scene;
                bestValue = value;
                bestGain = gain;
            }
        }
        if (!best || bestGain < total * WorthIt)
            break;
        for (Point& point : points)
            point.open = point.open && !best->footprint.containsPoint(point.position, Qt::OddEvenFill);
        choice.scenes.append(*best);
    }
    std::reverse(choice.scenes.begin(), choice.scenes.end());

    const auto closed = [](auto from, auto to) {
        return static_cast<double>(std::count_if(from, to, [](const Point& point) { return !point.open; })) /
               static_cast<double>(std::distance(from, to));
    };
    const auto middle = points.begin() + static_cast<std::ptrdiff_t>(regionPoints);
    choice.covered = closed(points.begin(), middle);
    choice.cityCovered = closed(middle, points.end());
    return choice;
}

quint64 imageBytes(const QList<Scene>& scenes, const GeoBounds& city, const GeoBounds& region)
{
    double bytes = 0.0;
    for (const Scene& scene : scenes) {
        const QRectF box = scene.footprint.boundingRect();
        bytes += static_cast<double>(scene.bytes) *
                 (shareOf(box, city) * FullShare + shareOf(box, region) * QuarterShare);
    }
    return static_cast<quint64>(bytes);
}

} // namespace TerraGlide
