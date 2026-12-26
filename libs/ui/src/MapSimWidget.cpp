// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/MapSimWidget.h"

#include "terraglide/geocore/Angles.h"
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/map2d/IMap2DView.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "terraglide/ui/FlightHud.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLocale>
#include <QSplitter>

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {
constexpr double MapInset = 0.02; ///< keep this share of the map between the glider and the edge
constexpr int HudMargin = 14;

// Arriving at a place the user searched for: high enough for the roofs, low enough to recognise it.
constexpr double LowestVisitM = 140.0;
constexpr double HighestVisitM = 600.0;
constexpr double VisitDistancePerHeight = 2.6;
constexpr double VisitAsideDeg = 13.0; ///< the place is seen beside the pilot, not behind

/// A point `metres` away from another one; exact enough for a few kilometres.
GeoPoint moved(const GeoPoint& from, double bearingDeg, double metres)
{
    constexpr double PerDegree = 111320.0;
    const double bearing = degreesToRadians(bearingDeg);
    return {from.latitudeDeg + std::cos(bearing) * metres / PerDegree,
            from.longitudeDeg + std::sin(bearing) * metres / (PerDegree * std::cos(degreesToRadians(from.latitudeDeg))),
            from.altitudeM};
}
} // namespace

MapSimWidget::MapSimWidget(QWidget* parent) : QWidget(parent)
{
    m_columns = new QSplitter(Qt::Horizontal, this);
    m_side = new QSplitter(Qt::Vertical, m_columns);
    m_map3d = createMapRenderer(m_columns);
    m_map2d = createMap2DView(m_side);
    m_columns->addWidget(m_map3d->widget());
    m_columns->addWidget(m_side);
    m_side->addWidget(m_map2d->widget());
    m_columns->setStretchFactor(0, 7);
    m_columns->setStretchFactor(1, 4);
    m_columns->setChildrenCollapsible(false);
    m_side->setChildrenCollapsible(false);

    m_hud = new FlightHud(m_map3d->widget());
    m_map3d->widget()->installEventFilter(this);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_columns);

    m_controller.setGroundHeight([this](const GeoPoint& point) { return m_map3d->groundHeight(point); });
    m_controller.setRoofHeight([this](const GeoPoint& point) { return m_map3d->roofHeight(point); });
    connect(&m_controller, &FlightController::stateChanged, this, &MapSimWidget::applyState);
    m_map2d->setGoToHandler([this](const GeoPoint& place) {
        GeoPoint target = place;
        const SimulationState& now = m_controller.state();
        const auto ground = m_map3d->groundHeight(place);
        target.altitudeM = ground && now.heightAboveGroundM ? *ground + *now.heightAboveGroundM : now.position.altitudeM;
        setPosition(target);
    });
    m_map2d->setPlaceHandler([this](const std::optional<Place>& place) {
        if (place)
            visit(*place);
        else
            m_map3d->setMarkedPlace(std::nullopt);
    });
    applyLanguage();
}

MapSimWidget::~MapSimWidget()
{
    m_controller.stop();
    m_controller.disconnect(this);
}

void MapSimWidget::setCatalog(const DataCatalog& catalog)
{
    m_catalog = catalog;
    m_controller.setBounds(catalog.bounds().shrunk(MapInset));
    m_map3d->loadCatalog(catalog);
    m_map2d->loadCatalog(catalog);
    restart();
}

bool MapSimWidget::setPosition(const GeoPoint& position)
{
    if (m_catalog && !m_catalog->bounds().contains(position))
        return false;
    return m_controller.placeAt(position, m_controller.state().headingDeg);
}

void MapSimWidget::visit(const Place& place)
{
    const SimulationState& now = m_controller.state();
    const double height = std::clamp(now.heightAboveGroundM.value_or(HighestVisitM), LowestVisitM, HighestVisitM);
    // Keep the direction of the flight when there is map on that side.
    for (const double turn : {0.0, 180.0, 90.0, 270.0}) {
        const double heading = normalizeDegrees360(now.headingDeg + turn);
        GeoPoint arrival = moved(place.position, heading + 180.0 + VisitAsideDeg, height * VisitDistancePerHeight);
        if (m_catalog && !m_catalog->bounds().shrunk(MapInset).contains(arrival))
            continue;
        const auto below = m_map3d->groundHeight(arrival);
        const auto there = m_map3d->groundHeight(place.position);
        arrival.altitudeM = below || there ? std::max(below.value_or(*there), there.value_or(*below)) + height
                                           : now.position.altitudeM;
        m_controller.placeAt(arrival, heading);
        break;
    }
    m_map3d->setMarkedPlace(place);
}

void MapSimWidget::startSearch()
{
    m_map2d->startSearch();
}

void MapSimWidget::restart()
{
    if (m_catalog)
        m_controller.placeAt(m_catalog->home(), m_catalog->homeHeadingDeg());
}

void MapSimWidget::setSidePanel(QWidget* panel)
{
    m_side->addWidget(panel);
    m_side->setStretchFactor(0, 1);
    m_side->setStretchFactor(1, 0);
}

void MapSimWidget::applyState(const SimulationState& state)
{
    m_map3d->setState(state);
    m_map2d->setState(state);
    m_hud->setState(state);
    emit stateChanged(state);
}

QString MapSimWidget::cameraModeName(CameraMode mode)
{
    switch (mode) {
    case CameraMode::Pilot: return tr("Pilot");
    case CameraMode::Orbit: return tr("Orbit");
    case CameraMode::TopDown: return tr("From above");
    case CameraMode::Fly: break;
    }
    return tr("Behind");
}

void MapSimWidget::applyLanguage()
{
    QString code = QStringLiteral("en");
    for (const Language language : LanguageManager::all()) {
        if (LanguageManager::localeFor(language).language() == QLocale().language())
            code = LanguageManager::code(language);
    }
    m_map2d->setLabelLanguage(code);
    m_map3d->setLabelLanguage(code);
}

void MapSimWidget::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        applyLanguage();
    QWidget::changeEvent(event);
}

bool MapSimWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_map3d->widget() && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        placeHud();
    return QWidget::eventFilter(watched, event);
}

void MapSimWidget::placeHud()
{
    const int available = m_map3d->widget()->width() - 2 * HudMargin;
    const QSize size(std::min(m_hud->sizeHint().width(), available), m_hud->sizeHint().height());
    m_hud->setGeometry((m_map3d->widget()->width() - size.width()) / 2, HudMargin, size.width(), size.height());
    m_hud->raise();
}

} // namespace TerraGlide
