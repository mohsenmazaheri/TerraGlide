// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/MapSimWidget.h"

#include "terraglide/i18n/LocalFormat.h"
#include "terraglide/map2d/IMap2DView.h"
#include "terraglide/map3d/IMapRenderer.h"

#include <QEvent>
#include <QLabel>
#include <QLocale>
#include <QSplitter>
#include <QVBoxLayout>

namespace TerraGlide {

MapSimWidget::MapSimWidget(QWidget* parent) : QWidget(parent)
{
    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_map3d = createMapRenderer(m_splitter);
    m_map2d = createMap2DView(m_splitter);
    m_splitter->addWidget(m_map3d->widget());
    m_splitter->addWidget(m_map2d->widget());
    m_splitter->setStretchFactor(0, 3);
    m_splitter->setStretchFactor(1, 2);

    m_hud = new QLabel(this);
    m_hud->setObjectName(QStringLiteral("hud"));
    m_hud->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_splitter, 1);
    layout->addWidget(m_hud);

    connect(&m_positionSource, &IPositionSource::positionChanged, this, [this](const GeoPoint& position) {
        m_state.position = position;
        publishState();
    });

    applyLanguage();
}

MapSimWidget::~MapSimWidget() = default;

void MapSimWidget::setCatalog(const DataCatalog& catalog)
{
    m_catalog = catalog;
    m_map3d->loadCatalog(catalog);
    m_map2d->loadCatalog(catalog);
    setPosition(catalog.home());
}

bool MapSimWidget::setPosition(const GeoPoint& position)
{
    return m_positionSource.setPosition(position);
}

void MapSimWidget::setCameraMode(CameraMode mode)
{
    if (m_state.mode == mode)
        return;
    m_state.mode = mode;
    publishState();
}

void MapSimWidget::setState(const SimulationState& state)
{
    if (!state.position.isValid())
        return;
    m_state = state;
    publishState();
}

void MapSimWidget::publishState()
{
    m_map3d->setState(m_state);
    m_map2d->setState(m_state);
    updateHud();
    emit stateChanged(m_state);
}

QString MapSimWidget::hudText() const
{
    return m_hud->text();
}

QString MapSimWidget::cameraModeName(CameraMode mode)
{
    switch (mode) {
    case CameraMode::Orbit: return tr("Orbit");
    case CameraMode::TopDown: return tr("Top-down");
    case CameraMode::Fly: break;
    }
    return tr("Fly");
}

void MapSimWidget::updateHud()
{
    const LocalFormat format{QLocale()};
    QStringList parts{
        tr("Latitude: %1").arg(format.latitude(m_state.position.latitudeDeg)),
        tr("Longitude: %1").arg(format.longitude(m_state.position.longitudeDeg)),
        tr("Altitude: %1").arg(format.altitude(m_state.position.altitudeM)),
        tr("Heading: %1").arg(format.heading(m_state.headingDeg)),
        tr("Speed: %1").arg(format.speed(m_state.speedMps)),
        tr("Mode: %1").arg(cameraModeName(m_state.mode)),
    };
    if (m_state.paused)
        parts.append(tr("Paused"));
    m_hud->setText(parts.join(QStringLiteral("   ")));
}

void MapSimWidget::applyLanguage()
{
    m_map2d->setLabelLanguage(QLocale().language() == QLocale::Persian ? QStringLiteral("fa") : QStringLiteral("en"));
    updateHud();
}

void MapSimWidget::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        applyLanguage();
    QWidget::changeEvent(event);
}

} // namespace TerraGlide
