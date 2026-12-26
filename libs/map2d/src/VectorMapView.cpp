// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "VectorMapView.h"

#include "PlaceSearch.h"
#include "terraglide/geocore/Angles.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/i18n/LocalFormat.h"
#include "terraglide/tiles/LabelPlacer.h"

#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QWheelEvent>

#include <cmath>

namespace TerraGlide {

namespace {

constexpr double MinimumZoom = 9.0;
constexpr double MaximumZoom = 17.5;
constexpr double InitialZoom = 14.0;     // the quarter around the start, not the whole city
constexpr int Margin = 12;
constexpr double BelowSearch = Margin + PlaceSearch::BarHeight + 10.0;
constexpr int CachedTiles = 260;         // 1 MB each
constexpr double TrackSpacingM = 25.0;
constexpr qsizetype TrackPoints = 4000;
constexpr double TeleportM = 3000.0;     // a longer jump starts a new track

const QColor Accent(0xE8, 0x4A, 0x27);
const QColor Ink(0x2B, 0x2A, 0x28);
const QColor Halo(255, 255, 255, 225);
constexpr double HaloWidth = 3.4;
constexpr int RepaintMs = 50; // the map moves slowly; the 3D view needs the time more

} // namespace

VectorMapView::VectorMapView(QWidget* parent)
    : QWidget(parent), m_tiles(CachedTiles), m_inkText(Ink, Halo, HaloWidth),
      m_districtText(QColor(0x5E, 0x5A, 0x66), Halo, HaloWidth), m_peakText(QColor(0x7A, 0x52, 0x2E), Halo, HaloWidth),
      m_roadText(QColor(0x55, 0x4A, 0x3E), Halo, HaloWidth)
{
    m_repaint.setSingleShot(true);
    m_repaint.setInterval(RepaintMs);
    connect(&m_repaint, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    setObjectName(QStringLiteral("map2d"));
    setMinimumSize(260, 220);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::OpenHandCursor);
    m_viewport.setZoom(InitialZoom, MinimumZoom, MaximumZoom);
    m_pool.setMaxThreadCount(std::max(1, QThread::idealThreadCount() / 3)); // leave room for the 3D view

    m_search = new PlaceSearch(this);
    connect(m_search, &PlaceSearch::finished, this, [this] { setFocus(); });
    connect(m_search, &PlaceSearch::cleared, this, [this] {
        m_marked.reset();
        update();
        if (m_visit)
            m_visit(std::nullopt);
    });
    connect(m_search, &PlaceSearch::placeChosen, this, [this](const Place& place) {
        m_marked = place;
        m_following = true;
        m_viewport.setZoom(std::max(m_viewport.zoom(), InitialZoom), MinimumZoom, MaximumZoom);
        update();
        if (m_visit)
            m_visit(place);
    });
}

VectorMapView::~VectorMapView()
{
    m_pool.clear();
    m_pool.waitForDone();
}

void VectorMapView::loadCatalog(const DataCatalog& catalog)
{
    ++m_generation;
    m_pool.clear();
    m_tiles.clear();
    m_pending.clear();
    m_places.clear();
    m_track.clear();
    m_following = true;
    m_marked.reset();
    m_search->reset();
    m_search->setFinder(nullptr);
    for (const DataLayer& layer : catalog.layersOf(LayerKind::VectorTiles)) {
        if (layer.exists && m_reader.open(layer.absolutePath)) {
            m_places = PlaceIndex::read(m_reader);
            readPlaceNames(layer.absolutePath, catalog.bounds());
            break;
        }
    }
    m_viewport.setCenter(catalog.home());
    m_viewport.setZoom(InitialZoom, MinimumZoom, MaximumZoom);
    update();
}

/// Fills the search in the background; it knows every street and shop, which takes about a second.
void VectorMapView::readPlaceNames(const QString& file, const GeoBounds& bounds)
{
    m_pool.start(
        [this, file, bounds, generation = m_generation] { // the view waits for its pool before it dies
            const auto finder = PlaceFinder::read(file, bounds);
            QMetaObject::invokeMethod(
                this,
                [this, finder, generation] {
                    if (generation == m_generation)
                        m_search->setFinder(finder);
                },
                Qt::QueuedConnection);
        },
        -1); // after the tiles that are on the screen
}

void VectorMapView::startSearch()
{
    m_search->start();
}

void VectorMapView::setState(const SimulationState& state)
{
    m_state = state;
    m_search->setPosition(state.position);
    if (m_track.isEmpty()) {
        m_track.append(state.position);
    } else {
        const double moved = Wgs84::chordDistanceM(m_track.last(), state.position);
        if (moved > TeleportM)
            m_track.clear();
        if (moved > TrackSpacingM)
            m_track.append(state.position);
        if (m_track.size() > TrackPoints)
            m_track.removeFirst();
    }
    if (m_following && !m_dragging)
        m_viewport.setCenter(state.position);
    if (!m_repaint.isActive())
        m_repaint.start();
}

void VectorMapView::setLabelLanguage(const QString& code)
{
    m_language = code;
    m_search->setLanguage(code);
    update();
}

void VectorMapView::requestTile(const TileId& id)
{
    if (m_pending.contains(id) || !m_reader.isOpen())
        return;
    m_pending.insert(id);
    const QByteArray bytes = m_reader.tile(id.zoom, id.x, id.y);
    m_pool.start([view = QPointer(this), id, bytes, generation = m_generation] {
        auto* painted = new PaintedTile(TilePainter::paint(id, bytes));
        // The view waits for its pool before it dies, so the pointer is valid here.
        QMetaObject::invokeMethod(
            view.data(),
            [view, id, generation, painted] {
                if (view && generation == view->m_generation) {
                    view->m_pending.remove(id);
                    view->m_tiles.insert(id, painted);
                    view->update();
                } else {
                    delete painted;
                }
            },
            Qt::QueuedConnection);
    });
}

bool VectorMapView::drawTile(QPainter& painter, const TileId& id, const QRectF& target)
{
    if (const PaintedTile* tile = m_tiles.object(id)) {
        // Slightly larger, so no gaps show between tiles at fractional zooms.
        painter.drawImage(target.adjusted(0, 0, 0.7, 0.7), tile->image);
        return true;
    }
    // While it loads: the matching part of a coarser tile.
    for (int up = 1; up <= 4 && id.zoom - up >= 0; ++up) {
        const TileId parent{id.zoom - up, id.x >> up, id.y >> up};
        if (const PaintedTile* tile = m_tiles.object(parent)) {
            const double part = TilePainter::ImagePixels / static_cast<double>(1 << up);
            painter.drawImage(target.adjusted(0, 0, 0.7, 0.7), tile->image,
                              QRectF((id.x - (parent.x << up)) * part, (id.y - (parent.y << up)) * part, part, part));
            break;
        }
    }
    return false;
}

void VectorMapView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0xE4, 0xE0, 0xD8));
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);

    if (!m_reader.isOpen()) {
        painter.setPen(Ink);
        painter.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap,
                         tr("The 2D map file was not found."));
        return;
    }
    const QList<TileId> tiles = m_viewport.visibleTiles(m_reader.minimumZoom(), m_reader.maximumZoom());
    for (const TileId& id : tiles) {
        if (!drawTile(painter, id, m_viewport.tileRect(id)))
            requestTile(id);
    }
    drawLabels(painter, tiles);
    drawTrack(painter);
    drawMarkedPlace(painter);
    drawGlider(painter);
    drawScale(painter);
    drawPosition(painter);
}

void VectorMapView::drawLabels(QPainter& painter, const QList<TileId>& tiles)
{
    LabelPlacer placer(rect().adjusted(4, 4, -4, -4));
    placer.place(QRectF(m_viewport.toScreen(m_state.position) - QPointF(16, 16), QSizeF(32, 32)), 0.0);
    placer.place(QRectF(Margin, Margin, width() - 2 * Margin, PlaceSearch::BarHeight), 0.0);
    placer.place(QRectF(Margin, BelowSearch, 190, 72), 0.0); // the position box
    if (m_marked)
        placer.place(QRectF(m_viewport.toScreen(m_marked->position) - QPointF(70, 34), QSizeF(140, 60)), 0.0);

    const double zoom = m_viewport.zoom();
    QFont font = this->font();
    for (const Place& place : m_places) {
        const bool district = place.kind == Place::Kind::District;
        if ((district && zoom < 12.2) || (place.kind == Place::Kind::Town && zoom < 10.0))
            continue;
        const QPointF at = m_viewport.toScreen(place.position);
        if (!rect().contains(at.toPoint()))
            continue;
        const bool peak = place.kind == Place::Kind::Peak;
        const QString name = place.name.text(m_language);
        const QString text = peak ? QStringLiteral("▲ ") + name : name;
        font.setPixelSize(place.kind == Place::Kind::City ? 19 : place.kind == Place::Kind::Town ? 15 : 12);
        font.setBold(place.kind == Place::Kind::City || place.kind == Place::Kind::Town);
        HaloText& style = peak ? m_peakText : district ? m_districtText : m_inkText;
        const QSizeF size = style.size(font, text);
        const QRectF box(at - QPointF(size.width() / 2, size.height() / 2), size);
        if (!placer.place(box, district ? 10.0 : 4.0))
            continue;
        style.draw(painter, at, font, text);
    }

    font.setPixelSize(11);
    font.setBold(false);
    QList<std::pair<const TileLabel*, QPointF>> roads;
    for (const TileId& id : tiles) {
        if (const PaintedTile* tile = m_tiles.object(id)) {
            const QRectF target = m_viewport.tileRect(id);
            for (const TileLabel& label : tile->labels)
                roads.append({&label, target.topLeft() + QPointF(label.at.x() * target.width(), label.at.y() * target.height())});
        }
    }
    std::stable_sort(roads.begin(), roads.end(),
                     [](const auto& a, const auto& b) { return a.first->importance > b.first->importance; });
    QHash<QString, QPointF> used; // the same street is cut into many pieces
    for (const auto& [label, at] : roads) {
        const QString text = label->name.text(m_language);
        if (used.contains(text) && QLineF(used.value(text), at).length() < 260.0)
            continue;
        const QSizeF size = m_roadText.size(font, text);
        const QTransform turn = QTransform().translate(at.x(), at.y()).rotate(label->angleDeg);
        const QRectF box = turn.mapRect(QRectF(-size.width() / 2, -size.height() / 2, size.width(), size.height()));
        if (!placer.place(box, 6.0))
            continue;
        used.insert(text, at);
        painter.save();
        painter.setTransform(turn, true);
        m_roadText.draw(painter, {0, 0}, font, text);
        painter.restore();
    }
}

/// A pin where the place is, with its name below.
void VectorMapView::drawMarkedPlace(QPainter& painter)
{
    if (!m_marked)
        return;
    const QPointF tip = m_viewport.toScreen(m_marked->position);
    QPainterPath pin;
    pin.moveTo(tip);
    pin.cubicTo(tip + QPointF(-3, -9), tip + QPointF(-11, -13), tip + QPointF(-11, -21));
    pin.arcTo(QRectF(tip.x() - 11, tip.y() - 32, 22, 22), 180.0, -180.0);
    pin.cubicTo(tip + QPointF(11, -13), tip + QPointF(3, -9), tip);
    painter.setPen(QPen(Qt::white, 1.6));
    painter.setBrush(Accent);
    painter.drawPath(pin);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    painter.drawEllipse(tip + QPointF(0, -21), 4.0, 4.0);
    QFont font = this->font();
    font.setPixelSize(14);
    font.setBold(true);
    m_inkText.draw(painter, tip + QPointF(0, 13), font, m_marked->name.text(m_language));
}

void VectorMapView::drawTrack(QPainter& painter)
{
    if (m_track.size() < 2)
        return;
    QPolygonF line;
    line.reserve(m_track.size() + 1);
    for (const GeoPoint& point : m_track)
        line.append(m_viewport.toScreen(point));
    line.append(m_viewport.toScreen(m_state.position));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 200), 5.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(line);
    painter.setPen(QPen(Accent, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(line);
}

void VectorMapView::drawGlider(QPainter& painter)
{
    painter.save();
    painter.translate(m_viewport.toScreen(m_state.position));
    painter.rotate(m_state.headingDeg);

    QRadialGradient light(QPointF(0, 0), 95.0); // what the camera looks at
    light.setColorAt(0.0, QColor(Accent.red(), Accent.green(), Accent.blue(), 120));
    light.setColorAt(1.0, QColor(Accent.red(), Accent.green(), Accent.blue(), 0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(light);
    painter.drawPie(QRectF(-95, -95, 190, 190), (90 - 27) * 16, 54 * 16);

    QPainterPath wing; // the canopy from above: a crescent, open towards the back
    wing.moveTo(-17, 5);
    wing.cubicTo(-12, -9, 12, -9, 17, 5);
    wing.cubicTo(10, -1.5, -10, -1.5, -17, 5);
    painter.setPen(QPen(Qt::white, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Accent);
    painter.drawPath(wing);
    painter.setBrush(Ink);
    painter.drawEllipse(QPointF(0, 3.5), 3.4, 3.4);
    painter.restore();
}

QRectF VectorMapView::centreButton() const
{
    return {width() - 44.0, BelowSearch, 32.0, 32.0};
}

void VectorMapView::drawScale(QPainter& painter)
{
    // The largest round distance that fits in 110 px.
    const double widest = m_viewport.metresPerPixel() * 110.0;
    const double power = std::pow(10.0, std::floor(std::log10(widest)));
    const double metres = power * (widest / power >= 5.0 ? 5.0 : widest / power >= 2.0 ? 2.0 : 1.0);
    const double pixels = metres / m_viewport.metresPerPixel();
    const QLocale locale;
    const QString text = metres >= 1000.0 ? tr("%1 km").arg(locale.toString(metres / 1000.0, 'g', 4))
                                          : tr("%1 m").arg(locale.toString(metres, 'g', 4));
    const QPointF left(14.0, height() - 16.0);
    for (const auto& [color, thickness] : {std::pair{QColor(255, 255, 255, 220), 5.0}, std::pair{Ink, 2.0}}) {
        painter.setPen(QPen(color, thickness, Qt::SolidLine, Qt::SquareCap));
        painter.drawPolyline(QPolygonF{left + QPointF(0, -6), left, left + QPointF(pixels, 0), left + QPointF(pixels, -6)});
    }
    QFont font = this->font();
    font.setPixelSize(12);
    font.setBold(true);
    m_inkText.draw(painter, left + QPointF(pixels / 2.0, -13), font, text);

    if (!m_following) {
        const QRectF button = centreButton();
        painter.setPen(QPen(QColor(0, 0, 0, 60), 1.0));
        painter.setBrush(Qt::white);
        painter.drawRoundedRect(button, 6, 6);
        painter.setPen(QPen(Accent, 2.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(button.center(), 6.5, 6.5);
        for (const QPointF& d : {QPointF(1, 0), QPointF(-1, 0), QPointF(0, 1), QPointF(0, -1)})
            painter.drawLine(button.center() + d * 6.5, button.center() + d * 10.5);
    }
}

QList<std::pair<QString, QString>> VectorMapView::positionLines() const
{
    const LocalFormat format{QLocale()};
    const GeoPoint& at = m_state.position;
    return {{tr("Lat"), format.latitude(at.latitudeDeg)},
            {tr("Long"), format.longitude(at.longitudeDeg)},
            {tr("Alt"), format.altitude(at.altitudeM)}};
}

/// Where the glider is right now, in the top left corner below the search.
void VectorMapView::drawPosition(QPainter& painter)
{
    constexpr double LineHeight = 20.0;
    constexpr double Padding = 10.0;
    const QList<std::pair<QString, QString>> lines = positionLines();
    QFont captionFont = font();
    captionFont.setPixelSize(12);
    QFont valueFont = captionFont;
    valueFont.setPixelSize(13);
    valueFont.setBold(true);
    double captions = 0.0;
    double values = 0.0;
    for (const auto& [caption, value] : lines) {
        captions = std::max(captions, QFontMetricsF(captionFont).horizontalAdvance(caption));
        values = std::max(values, QFontMetricsF(valueFont).horizontalAdvance(value));
    }
    values = std::ceil(values / 12.0) * 12.0; // the box must not tremble with the digits
    const QRectF box(Margin, BelowSearch, 2.0 * Padding + captions + 10.0 + values, 2.0 * 6.0 + LineHeight * static_cast<double>(lines.size()));
    painter.setPen(QPen(QColor(0, 0, 0, 45), 1.0));
    painter.setBrush(QColor(255, 255, 255, 232));
    painter.drawRoundedRect(box, 7, 7);

    const bool mirrored = layoutDirection() == Qt::RightToLeft;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QRectF line(box.left() + Padding, box.top() + 6.0 + LineHeight * static_cast<double>(i), box.width() - 2.0 * Padding, LineHeight);
        painter.setFont(captionFont);
        painter.setPen(QColor(0x6B, 0x66, 0x5E));
        painter.drawText(line, Qt::AlignAbsolute | Qt::AlignVCenter | (mirrored ? Qt::AlignRight : Qt::AlignLeft), lines[i].first);
        painter.setFont(valueFont);
        painter.setPen(Ink);
        painter.drawText(line, Qt::AlignAbsolute | Qt::AlignVCenter | (mirrored ? Qt::AlignLeft : Qt::AlignRight), lines[i].second);
    }
}

void VectorMapView::resizeEvent(QResizeEvent*)
{
    m_viewport.setSize(size());
    m_search->setArea(rect().adjusted(Margin, Margin, -Margin, -Margin));
}

void VectorMapView::wheelEvent(QWheelEvent* event)
{
    const double zoom = m_viewport.zoom() + event->angleDelta().y() / 120.0 * 0.35;
    if (m_following)
        m_viewport.setZoom(zoom, MinimumZoom, MaximumZoom);
    else
        m_viewport.zoomAt(event->position(), zoom, MinimumZoom, MaximumZoom);
    update();
    event->accept();
}

void VectorMapView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    if (!m_following && centreButton().contains(event->position())) {
        m_following = true;
        m_viewport.setCenter(m_state.position);
        update();
        return;
    }
    m_dragging = true;
    m_dragFrom = event->position();
    setCursor(Qt::ClosedHandCursor);
}

void VectorMapView::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragging)
        return;
    const QPointF moved = event->position() - m_dragFrom;
    if (m_following && moved.manhattanLength() < 4.0)
        return; // a click, not a drag
    m_following = false;
    m_viewport.pan(moved);
    m_dragFrom = event->position();
    update();
}

void VectorMapView::mouseReleaseEvent(QMouseEvent*)
{
    m_dragging = false;
    setCursor(Qt::OpenHandCursor);
}

void VectorMapView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_goTo)
        return;
    m_following = true;
    m_goTo(m_viewport.toGeo(event->position()));
}

} // namespace TerraGlide
