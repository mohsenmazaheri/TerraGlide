// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceholderMap2DView.h"

#include <QEvent>

namespace TerraGlide {

PlaceholderMap2DView::PlaceholderMap2DView(QWidget* parent) : QLabel(parent)
{
    setObjectName(QStringLiteral("map2dPlaceholder"));
    setAlignment(Qt::AlignCenter);
    setWordWrap(true);
    setMinimumSize(240, 240);
    setFrameShape(QFrame::StyledPanel);
    refresh();
}

void PlaceholderMap2DView::loadCatalog(const DataCatalog& catalog)
{
    const QList<DataLayer> basemaps = catalog.layersOf(LayerKind::VectorTiles);
    m_hasBasemap = !basemaps.isEmpty() && basemaps.first().exists;
    refresh();
}

void PlaceholderMap2DView::setState(const SimulationState& state)
{
    m_state = state;
}

void PlaceholderMap2DView::setLabelLanguage(const QString& code)
{
    m_labelLanguage = code;
}

void PlaceholderMap2DView::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        refresh();
    QLabel::changeEvent(event);
}

void PlaceholderMap2DView::refresh()
{
    QString text = tr("2D map (MapLibre) — coming in phase 5");
    if (m_hasBasemap)
        text += QLatin1Char('\n') + tr("Basemap found");
    setText(text);
}

} // namespace TerraGlide
