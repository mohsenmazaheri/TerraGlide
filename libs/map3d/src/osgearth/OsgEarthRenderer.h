// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/map3d/CameraRig.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "osgearth/CityScene.h"
#include "osgearth/TerrainHeights.h"
#include "terraglide/tiles/PlaceIndex.h"

#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QTimer>

#include <osg/MatrixTransform>
#include <osg/ref_ptr>

#include <memory>
#include <optional>

namespace osgViewer {
class Viewer;
class GraphicsWindowEmbedded;
} // namespace osgViewer
namespace osgEarth {
class Map;
class MapNode;
} // namespace osgEarth

namespace TerraGlide {

class PlaceOverlay;

/// osgEarth terrain inside a QOpenGLWidget with the paraglider, a sky and place names. OSG renders into
/// Qt's framebuffer object. The camera follows the glider (CameraRig); left-drag looks around, the wheel
/// changes the distance, a double-click resets the view.
class OsgEarthRenderer final : public QOpenGLWidget, public IMapRenderer
{
    Q_OBJECT

public:
    explicit OsgEarthRenderer(QWidget* parent = nullptr);
    ~OsgEarthRenderer() override;

    [[nodiscard]] QWidget* widget() override { return this; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("osgearth"); }

    void loadCatalog(const DataCatalog& catalog) override;
    void setState(const SimulationState& state) override;
    void setLabelLanguage(const QString& code) override;
    void setMarkedPlace(const std::optional<Place>& place) override;
    [[nodiscard]] std::optional<double> groundHeight(const GeoPoint& point) const override;
    [[nodiscard]] std::optional<double> roofHeight(const GeoPoint& point) const override;
    [[nodiscard]] const CityScene& city() const { return m_city; }

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    struct Label
    {
        Place place;
        osg::Vec3d world;       ///< ECEF, on the ground
        bool grounded = false;  ///< height already looked up
        bool hidden = false;    ///< behind a mountain
    };

    void applyMap();
    void updateCamera();
    void updateLabels();
    void ground(Label& label) const;
    void logFrameRate();
    [[nodiscard]] bool isBehindTerrain(const GeoPoint& eye, const GeoPoint& place) const;
    void setProjection(int width, int height);
    [[nodiscard]] QSize pixelSize() const;

    osg::ref_ptr<osgViewer::Viewer> m_viewer;
    osg::ref_ptr<osgViewer::GraphicsWindowEmbedded> m_window;
    osg::ref_ptr<osgEarth::Map> m_map;
    osg::ref_ptr<osgEarth::MapNode> m_mapNode;
    osg::ref_ptr<osg::MatrixTransform> m_glider;
    osg::ref_ptr<osg::MatrixTransform> m_sky;
    std::shared_ptr<TerrainHeights> m_heights = std::make_shared<TerrainHeights>();
    CityScene m_city;
    PlaceOverlay* m_overlay = nullptr;
    QList<Label> m_labels;
    std::optional<Label> m_marked;
    QString m_language = QStringLiteral("en");
    std::optional<SimulationState> m_state;
    CameraRig m_rig;
    QPointF m_dragFrom;
    qsizetype m_nextVisibilityCheck = 0;
    QTimer m_frameTimer;
    QElapsedTimer m_sinceFrame;
    QElapsedTimer m_statistics;
    int m_framesCounted = 0;
    qint64 m_slowestFrameMs = 0;
};

} // namespace TerraGlide
