// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/city/CityTile.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <QLineF>

namespace TerraGlide {

namespace {

double cross(const QPointF& a, const QPointF& b, const QPointF& c)
{
    return (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
}

bool inTriangle(const QPointF& p, const QPointF& a, const QPointF& b, const QPointF& c)
{
    return cross(a, b, p) >= 0.0 && cross(b, c, p) >= 0.0 && cross(c, a, p) >= 0.0;
}

bool crosses(const QPointF& a, const QPointF& b, const QPointF& c, const QPointF& d)
{
    return cross(a, b, c) * cross(a, b, d) < 0.0 && cross(c, d, a) * cross(c, d, b) < 0.0;
}

/// Whether the segment from a to b runs exactly through p.
bool touches(const QPointF& a, const QPointF& b, const QPointF& p)
{
    if (p == a || p == b || std::abs(cross(a, b, p)) > 1e-9)
        return false;
    return QPointF::dotProduct(p - a, p - b) < 0.0;
}

/// Whether the direction towards `to` starts inside the polygon at corner i.
bool startsInside(const QList<int>& ring, qsizetype i, const QPointF& to, const QList<QPointF>& points)
{
    const qsizetype n = ring.size();
    const QPointF& before = points[ring[(i + n - 1) % n]];
    const QPointF& here = points[ring[i]];
    const QPointF& after = points[ring[(i + 1) % n]];
    const bool leftOfBoth = cross(before, here, to) > 0.0 && cross(here, after, to) > 0.0;
    const bool leftOfOne = cross(before, here, to) > 0.0 || cross(here, after, to) > 0.0;
    return cross(before, here, after) >= 0.0 ? leftOfBoth : leftOfOne;
}

/// Joins hole `which` to the ring with the shortest bridge that meets no edge of the ring or any hole.
void joinHole(QList<int>& ring, const QList<QList<int>>& holes, qsizetype which, const QList<QPointF>& points)
{
    const QList<int>& hole = holes[which];
    qsizetype bestRing = -1;
    qsizetype bestHole = 0;
    double best = std::numeric_limits<double>::max();
    for (qsizetype i = 0; i < ring.size(); ++i) {
        for (qsizetype j = 0; j < hole.size(); ++j) {
            const QPointF from = points[ring[i]];
            const QPointF to = points[hole[j]];
            const double length = QLineF(from, to).length();
            if (length >= best || !startsInside(ring, i, to, points))
                continue;
            const auto blocks = [&](const QList<int>& loop) {
                for (qsizetype k = 0; k < loop.size(); ++k) {
                    const QPointF& a = points[loop[k]];
                    if (touches(from, to, a) || crosses(from, to, a, points[loop[(k + 1) % loop.size()]]))
                        return true;
                }
                return false;
            };
            if (blocks(ring) || std::any_of(holes.begin() + which, holes.end(), blocks))
                continue;
            best = length;
            bestRing = i;
            bestHole = j;
        }
    }
    if (bestRing < 0)
        return; // damaged data: the courtyard is roofed over
    QList<int> bridge;
    for (qsizetype j = 0; j <= hole.size(); ++j)
        bridge.append(hole[(bestHole + j) % hole.size()]);
    bridge.append(ring[bestRing]);
    for (qsizetype j = 0; j < bridge.size(); ++j)
        ring.insert(bestRing + 1 + j, bridge[j]);
}

} // namespace

QList<int> triangulate(const QPolygonF& outline, const QList<QPolygonF>& holes)
{
    QList<QPointF> points;
    QList<int> ring;
    QList<QList<int>> loops;
    for (const QPointF& point : outline) {
        ring.append(static_cast<int>(points.size()));
        points.append(point);
    }
    for (const QPolygonF& hole : holes) {
        QList<int> loop;
        for (const QPointF& point : hole) {
            loop.append(static_cast<int>(points.size()));
            points.append(point);
        }
        if (loop.size() >= 3)
            loops.append(loop);
    }
    for (qsizetype i = 0; i < loops.size(); ++i)
        joinHole(ring, loops, i, points);

    QList<int> triangles; // ear clipping
    triangles.reserve(ring.size() * 3);
    qsizetype at = 0;
    qsizetype failures = 0;
    while (ring.size() > 3) {
        const qsizetype n = ring.size();
        at %= n;
        const int a = ring[(at + n - 1) % n];
        const int b = ring[at];
        const int c = ring[(at + 1) % n];
        const double turn = cross(points[a], points[b], points[c]);
        bool ear = turn > 0.0;
        for (qsizetype i = 0; ear && i < n; ++i) {
            const QPointF& p = points[ring[i]];
            if (p != points[a] && p != points[b] && p != points[c] &&
                inTriangle(p, points[a], points[b], points[c]))
                ear = false;
        }
        if (!ear && turn != 0.0 && failures < n) {
            ++failures;
            ++at;
            continue;
        }
        if (ear)
            triangles.append({a, b, c});
        // Points on a straight line vanish; a ring that crosses itself is cut anyway, so the loop always
        // ends.
        ring.removeAt(at);
        failures = 0;
    }
    if (ring.size() == 3 && cross(points[ring[0]], points[ring[1]], points[ring[2]]) > 0.0)
        triangles.append({ring[0], ring[1], ring[2]});
    return triangles;
}

} // namespace TerraGlide
