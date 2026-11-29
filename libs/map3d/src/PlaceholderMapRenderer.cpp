// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceholderMapRenderer.h"

#include <QEvent>
#include <QLocale>

namespace TerraGlide {

PlaceholderMapRenderer::PlaceholderMapRenderer(QWidget* parent) : QLabel(parent)
{
    setObjectName(QStringLiteral("map3dPlaceholder"));
    setAlignment(Qt::AlignCenter);
    setWordWrap(true);
    setMinimumSize(320, 240);
    setFrameShape(QFrame::StyledPanel);
    refresh();
}

void PlaceholderMapRenderer::loadCatalog(const DataCatalog& catalog)
{
    m_catalogName = catalog.name();
    m_layerCount = static_cast<int>(catalog.layers().size());
    m_missingCount = static_cast<int>(catalog.missingFiles().size());
    refresh();
}

void PlaceholderMapRenderer::setState(const SimulationState& state)
{
    m_state = state;
}

void PlaceholderMapRenderer::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        refresh();
    QLabel::changeEvent(event);
}

void PlaceholderMapRenderer::refresh()
{
    const QLocale locale;
    QString text = tr("3D view (osgEarth) — coming in phase 3");
    if (!m_catalogName.isEmpty()) {
        text += QLatin1Char('\n') + tr("Data set: %1 — layers: %2").arg(m_catalogName, locale.toString(m_layerCount));
        if (m_missingCount > 0)
            text += QLatin1Char('\n') + tr("Missing files: %1").arg(locale.toString(m_missingCount));
    }
    setText(text);
}

} // namespace TerraGlide
