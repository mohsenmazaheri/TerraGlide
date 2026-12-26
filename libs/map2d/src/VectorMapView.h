// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "MapViewport.h"
#include "TilePainter.h"
#include "terraglide/map2d/IMap2DView.h"
#include "terraglide/tiles/HaloText.h"
#include "terraglide/tiles/MbtilesReader.h"
#include "terraglide/tiles/PlaceIndex.h"

#include <QCache>
#include <QSet>
#include <QThreadPool>
#include <QTimer>
#include <QWidget>

namespace TerraGlide {

/// OpenStreetMap basemap from an MBTiles file with the glider, its track and its view direction.
/// Tiles are painted on worker threads. Wheel = zoom, drag = look around, double-click = go there;
/// dragging stops following the glider until the next click on the centre button or a new map.
class VectorMapView final : public QWidget, public IMap2DView
{
    Q_OBJECT

public:
    explicit VectorMapView(QWidget* parent = nullptr);
    ~VectorMapView() override;

    [[nodiscard]] QWidget* widget() override { return this; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("vector"); }

    void loadCatalog(const DataCatalog& catalog) override;
    void setState(const SimulationState& state) override;
    void setLabelLanguage(const QString& code) override;
    [[nodiscard]] QString labelLanguage() const override { return m_language; }
    void setGoToHandler(std::function<void(const GeoPoint&)> handler) override { m_goTo = std::move(handler); }

    [[nodiscard]] const MapViewport& viewport() const { return m_viewport; }
    [[nodiscard]] bool isFollowing() const { return m_following; }
    /// The lines of the position box: caption and value of latitude, longitude and altitude.
    [[nodiscard]] QList<std::pair<QString, QString>> positionLines() const;
    [[nodiscard]] qsizetype placeCount() const { return m_places.size(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void requestTile(const TileId& id);
    bool drawTile(QPainter& painter, const TileId& id, const QRectF& target);
    void drawLabels(QPainter& painter, const QList<TileId>& tiles);
    void drawTrack(QPainter& painter);
    void drawGlider(QPainter& painter);
    void drawScale(QPainter& painter);
    void drawPosition(QPainter& painter);
    [[nodiscard]] QRectF centreButton() const;

    MbtilesReader m_reader;
    QList<Place> m_places;
    MapViewport m_viewport;
    QCache<TileId, PaintedTile> m_tiles;
    QSet<TileId> m_pending;
    QThreadPool m_pool;
    int m_generation = 0; ///< grows with every new map, so late tiles of the old one are dropped
    QString m_language = QStringLiteral("en");
    SimulationState m_state;
    QList<GeoPoint> m_track;
    std::function<void(const GeoPoint&)> m_goTo;
    HaloText m_inkText;
    HaloText m_districtText;
    HaloText m_peakText;
    HaloText m_roadText;
    QTimer m_repaint; ///< collects state changes into fewer repaints
    QPointF m_dragFrom;
    bool m_dragging = false;
    bool m_following = true;
};

} // namespace TerraGlide
