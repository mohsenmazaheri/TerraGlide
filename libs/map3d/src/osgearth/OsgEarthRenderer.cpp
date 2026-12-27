// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/OsgEarthRenderer.h"

#include "osgearth/EarthMapBuilder.h"
#include "osgearth/GliderModel.h"
#include "osgearth/PlaceOverlay.h"
#include "osgearth/SkyAndHaze.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/geocore/LocalFrame.h"
#include "terraglide/tiles/MbtilesReader.h"

#include <algorithm>
#include <cmath>
#include <osgEarth/GLUtils>
#include <osgEarth/MapNode>
#include <osgViewer/Viewer>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QWheelEvent>

namespace TerraGlide {

namespace {

// Frame rate every five seconds: QT_LOGGING_RULES="terraglide.map3d.debug=true"
Q_LOGGING_CATEGORY(logMap3d, "terraglide.map3d", QtInfoMsg)

constexpr int FrameIntervalMs = 16; // ~60 fps
constexpr double FieldOfViewDeg = 48.0;
constexpr double TeleportM = 1500.0;
constexpr double DistrictRangeM = 9000.0;
constexpr double PeakRangeM = 45000.0;
constexpr qsizetype VisibilityChecksPerFrame = 6;

osg::Vec3d toOsg(const Ecef& p)
{
    return {p.x, p.y, p.z};
}

osg::Vec3d toOsg(const Enu& p)
{
    return {p.east, p.north, p.up};
}

osg::Matrixd localToWorld(const GeoPoint& point)
{
    osg::Matrixd matrix;
    osgEarth::GeoPoint(osgEarth::SpatialReference::get("wgs84"), point.longitudeDeg, point.latitudeDeg,
                       point.altitudeM, osgEarth::ALTMODE_ABSOLUTE)
        .createLocalToWorld(matrix);
    return matrix;
}

} // namespace

OsgEarthRenderer::OsgEarthRenderer(QWidget* parent) : QOpenGLWidget(parent)
{
    setObjectName(QStringLiteral("map3dOsgEarth"));
    setMinimumSize(360, 280);
    setFocusPolicy(Qt::StrongFocus);

    // OSG from conda-forge still uses fixed-function state next to osgEarth's shaders. Without
    // DeprecatedFunctions Qt asks for a forward-compatible context, where that state is an error and
    // nothing is drawn.
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setVersion(4, 6);
    format.setProfile(QSurfaceFormat::CompatibilityProfile);
    format.setOption(QSurfaceFormat::DeprecatedFunctions);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSamples(4);
    setFormat(format);

    m_overlay = new PlaceOverlay(this);
    EarthMapBuilder::initializeOsgEarth();
    m_frameTimer.setInterval(FrameIntervalMs);
    m_frameTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_frameTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

OsgEarthRenderer::~OsgEarthRenderer()
{
    m_frameTimer.stop();
    if (m_viewer && context()) { // release OSG's GL objects while the context still exists
        makeCurrent();
        m_viewer->setSceneData(nullptr);
        m_viewer = nullptr;
        doneCurrent();
    }
}

void OsgEarthRenderer::loadCatalog(const DataCatalog& catalog)
{
    const std::shared_ptr<const City> city = City::load(catalog);
    const osg::ref_ptr<osgEarth::Map> previous = m_map;
    m_map = EarthMapBuilder::build(catalog, city);
    m_heights = std::make_shared<TerrainHeights>(); // the city's workers may still read the old ones
    m_heights->load(catalog);
    m_city.load(city, m_heights);
    m_labels.clear();
    m_marked.reset();
    m_nextVisibilityCheck = 0;
    for (const DataLayer& layer : catalog.layersOf(LayerKind::VectorTiles)) {
        MbtilesReader tiles;
        if (layer.exists && tiles.open(layer.absolutePath)) {
            for (const Place& place : PlaceIndex::read(tiles))
                m_labels.append({place, {}, false, false});
            break;
        }
    }
    m_state.reset();
    m_rig.resetLook();
    if (m_viewer) {
        makeCurrent();
        applyMap();
        doneCurrent();
    }
    if (previous)
        EarthMapBuilder::closeFiles(*previous);
}

void OsgEarthRenderer::setState(const SimulationState& state)
{
    if (!m_state || Wgs84::chordDistanceM(m_state->position, state.position) > TeleportM)
        m_rig.snapTo(state.headingDeg);
    if (m_state && m_state->mode != state.mode)
        m_rig.resetLook();
    m_state = state;
}

void OsgEarthRenderer::setLabelLanguage(const QString& code)
{
    m_language = code;
}

void OsgEarthRenderer::setMarkedPlace(const std::optional<Place>& place)
{
    m_marked.reset();
    if (!place)
        return;
    m_marked = Label{*place, {}, false, false};
    ground(*m_marked);
}

void OsgEarthRenderer::ground(Label& label) const
{
    label.place.position.altitudeM = groundHeight(label.place.position).value_or(0.0);
    label.world = toOsg(Wgs84::toEcef(label.place.position));
    label.grounded = true;
}

std::optional<double> OsgEarthRenderer::groundHeight(const GeoPoint& point) const
{
    return m_heights->at(point);
}

std::optional<double> OsgEarthRenderer::roofHeight(const GeoPoint& point) const
{
    return m_city.roofHeight(point);
}

QSize OsgEarthRenderer::pixelSize() const
{
    const double scale = devicePixelRatioF();
    return {std::max(1, static_cast<int>(std::lround(width() * scale))),
            std::max(1, static_cast<int>(std::lround(height() * scale)))};
}

void OsgEarthRenderer::setProjection(int width, int height)
{
    osg::Camera* camera = m_viewer->getCamera();
    camera->setViewport(0, 0, width, height);
    camera->setProjectionMatrixAsPerspective(FieldOfViewDeg, static_cast<double>(width) / height, 1.0, 1e6);
}

void OsgEarthRenderer::initializeGL()
{
    const QSize size = pixelSize();
    m_viewer = new osgViewer::Viewer();
    m_viewer->setThreadingModel(osgViewer::ViewerBase::SingleThreaded); // Qt owns the GL context
    m_viewer->setKeyEventSetsDone(0);
    m_viewer->setQuitEventSetsDone(false);

    m_window = new osgViewer::GraphicsWindowEmbedded(0, 0, size.width(), size.height());
    osg::Camera* camera = m_viewer->getCamera();
    camera->setGraphicsContext(m_window.get());
    camera->setClearColor(osg::Vec4(0.80F, 0.87F, 0.93F, 1.0F));
    camera->setNearFarRatio(0.00002); // the glider is 25 m away, the mountains 60 km
    camera->setSmallFeatureCullingPixelSize(-1.0F);
    setProjection(size.width(), size.height());
    osgEarth::GLUtils::setGlobalDefaults(camera->getOrCreateStateSet());

    m_viewer->setRealizeOperation(new osgEarth::GL3RealizeOperation());
    m_viewer->realize();
    m_glider = new osg::MatrixTransform();
    m_glider->addChild(createGliderModel());
    m_sky = createSkyDome();
    applyMap();
    m_sinceFrame.start();
    m_frameTimer.start();
}

void OsgEarthRenderer::applyMap()
{
    if (!m_map)
        return;
    m_mapNode = new osgEarth::MapNode(m_map.get());
    m_mapNode->getTerrainOptions().setColor(
        osgEarth::Color(0.72F, 0.68F, 0.58F, 1.0F));         // where there is no imagery
    m_mapNode->getTerrainOptions().setTilePixelSize(192.0F); // sharper than the default
    m_mapNode->setEnableLighting(false); // the satellite images already contain the sunlight
    installHaze(m_mapNode->getOrCreateStateSet());

    osg::ref_ptr<osg::Group> root = new osg::Group();
    root->addChild(m_sky);
    root->addChild(m_mapNode);
    root->addChild(m_city.node());
    root->addChild(m_glider);
    m_viewer->setSceneData(root);
}

void OsgEarthRenderer::resizeGL(int, int)
{
    if (!m_window)
        return;
    const QSize size = pixelSize();
    m_window->resized(0, 0, size.width(), size.height());
    setProjection(size.width(), size.height());
}

void OsgEarthRenderer::resizeEvent(QResizeEvent* event)
{
    QOpenGLWidget::resizeEvent(event);
    m_overlay->setGeometry(rect());
}

void OsgEarthRenderer::paintGL()
{
    if (!m_viewer)
        return;
    updateCamera();
    m_window->setDefaultFboId(defaultFramebufferObject()); // Qt's framebuffer object, not framebuffer 0
    m_viewer->frame();
    // Transparent image layers leave alpha below 1, and Qt would mix the window behind into the picture.
    QOpenGLFunctions* gl = context()->functions();
    gl->glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    gl->glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    gl->glClear(GL_COLOR_BUFFER_BIT);
    gl->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    updateLabels();
    logFrameRate();
}

void OsgEarthRenderer::logFrameRate()
{
    if (!logMap3d().isDebugEnabled())
        return;
    if (!m_statistics.isValid())
        m_statistics.start();
    ++m_framesCounted;
    if (m_statistics.elapsed() < 5000)
        return;
    qCDebug(logMap3d) << "frames per second:"
                      << m_framesCounted * 1000.0 / static_cast<double>(m_statistics.elapsed())
                      << "slowest frame (ms):" << m_slowestFrameMs << "city meshes:" << m_city.meshCount()
                      << reinterpret_cast<const char*>(context()->functions()->glGetString(GL_RENDERER));
    m_framesCounted = 0;
    m_slowestFrameMs = 0;
    m_statistics.restart();
}

void OsgEarthRenderer::updateCamera()
{
    const qint64 frameMs = m_sinceFrame.restart();
    m_slowestFrameMs = std::max(m_slowestFrameMs, frameMs);
    const double seconds = std::min(static_cast<double>(frameMs) / 1000.0, 0.25);
    if (!m_state)
        return;
    m_rig.follow(m_state->headingDeg, seconds);
    const osg::Matrixd toWorld = localToWorld(m_state->position);
    const CameraView view = m_rig.view(*m_state);
    const osg::Vec3d eye = toOsg(view.eye) * toWorld;
    const osg::Vec3d up = osg::Matrixd::transform3x3(toOsg(view.up), toWorld);
    m_viewer->getCamera()->setViewMatrixAsLookAt(eye, toOsg(view.target) * toWorld, up);

    osg::Matrixd sky = toWorld;
    sky.setTrans(eye);
    m_sky->setMatrix(sky);
    m_city.update(Wgs84::fromEcef({eye.x(), eye.y(), eye.z()}));

    const auto radians = [](double degrees) { return osg::DegreesToRadians(degrees); };
    m_glider->setMatrix(osg::Matrixd::rotate(radians(m_state->rollDeg), osg::Y_AXIS) *
                        osg::Matrixd::rotate(radians(m_state->pitchDeg), osg::X_AXIS) *
                        osg::Matrixd::rotate(radians(-m_state->headingDeg), osg::Z_AXIS) * toWorld);
    m_glider->setNodeMask(m_state->mode == CameraMode::Pilot ? 0U : ~0U);
}

bool OsgEarthRenderer::isBehindTerrain(const GeoPoint& eye, const GeoPoint& place) const
{
    constexpr int Samples = 14;
    constexpr double ToleranceM = 25.0;
    for (int i = 1; i < Samples; ++i) {
        const double t = static_cast<double>(i) / Samples;
        const GeoPoint point{eye.latitudeDeg + (place.latitudeDeg - eye.latitudeDeg) * t,
                             eye.longitudeDeg + (place.longitudeDeg - eye.longitudeDeg) * t, 0.0};
        const double line = eye.altitudeM + (place.altitudeM - eye.altitudeM) * t;
        if (const auto ground = groundHeight(point); ground && *ground > line + ToleranceM)
            return true;
    }
    return false;
}

void OsgEarthRenderer::updateLabels()
{
    if (!m_state)
        return;
    const osg::Camera* camera = m_viewer->getCamera();
    const osg::Matrixd toClip = camera->getViewMatrix() * camera->getProjectionMatrix();
    osg::Vec3d eye;
    osg::Vec3d center;
    osg::Vec3d up;
    camera->getViewMatrixAsLookAt(eye, center, up);
    const GeoPoint eyePoint = Wgs84::fromEcef({eye.x(), eye.y(), eye.z()});

    // The line of sight changes slowly: a few labels per frame are enough.
    qsizetype checks = 0;
    for (qsizetype i = 0; i < m_labels.size() && checks < VisibilityChecksPerFrame; ++i) {
        m_nextVisibilityCheck = (m_nextVisibilityCheck + 1) % m_labels.size();
        Label& label = m_labels[m_nextVisibilityCheck];
        const double range = label.place.kind == Place::Kind::District ? DistrictRangeM : PeakRangeM;
        if (Wgs84::chordDistanceM(eyePoint, label.place.position) > range * 1.15)
            continue;
        if (!label.grounded)
            ground(label);
        label.hidden = isBehindTerrain(eyePoint, label.place.position);
        ++checks;
    }

    QList<PlaceMark> marks;
    const auto add = [&](const Label& label, bool marked) {
        const double distance = (label.world - eye).length();
        const osg::Vec4d clip = osg::Vec4d(label.world, 1.0) * toClip;
        if (clip.w() <= 0.0 || std::abs(clip.x()) > clip.w() || std::abs(clip.y()) > clip.w())
            return;
        PlaceMark mark;
        mark.at = {(clip.x() / clip.w() + 1.0) / 2.0 * width(), (1.0 - clip.y() / clip.w()) / 2.0 * height()};
        mark.text = label.place.name.text(m_language);
        mark.distanceM = distance;
        mark.major = label.place.kind == Place::Kind::City || label.place.kind == Place::Kind::Town;
        mark.peak = label.place.kind == Place::Kind::Peak;
        mark.marked = marked;
        marks.append(mark);
    };
    if (m_marked)
        add(*m_marked, true);
    for (const Label& label : m_labels) {
        if (!label.grounded || label.hidden)
            continue;
        if ((label.world - eye).length() >
            (label.place.kind == Place::Kind::District ? DistrictRangeM : PeakRangeM))
            continue;
        if (m_marked && label.place.position.latitudeDeg == m_marked->place.position.latitudeDeg &&
            label.place.position.longitudeDeg == m_marked->place.position.longitudeDeg)
            continue; // already there, with a pin
        add(label, false);
    }
    m_overlay->setMarks(marks);
}

void OsgEarthRenderer::mousePressEvent(QMouseEvent* event)
{
    m_dragFrom = event->position();
}

void OsgEarthRenderer::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton))
        return;
    const QPointF moved = event->position() - m_dragFrom;
    m_dragFrom = event->position();
    m_rig.rotate(moved.x() * 0.35, moved.y() * 0.25);
}

void OsgEarthRenderer::mouseDoubleClickEvent(QMouseEvent*)
{
    m_rig.resetLook();
}

void OsgEarthRenderer::wheelEvent(QWheelEvent* event)
{
    m_rig.zoom(event->angleDelta().y() / 120.0);
    event->accept();
}

} // namespace TerraGlide
