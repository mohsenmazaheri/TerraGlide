// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/HaloText.h"

#include <QFontMetricsF>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace TerraGlide {

namespace {
constexpr int CachedLabels = 600;
} // namespace

HaloText::HaloText(const QColor& text, const QColor& halo, double haloWidth)
    : m_text(text), m_halo(halo), m_haloWidth(haloWidth), m_cache(CachedLabels)
{
}

const HaloText::Rendered& HaloText::rendered(const QFont& font, const QString& text, double pixelRatio)
{
    const QString key = QStringLiteral("%1|%2|%3|%4").arg(font.pixelSize()).arg(font.bold()).arg(pixelRatio).arg(text);
    if (const Rendered* found = m_cache.object(key))
        return *found;
    const QRectF box = QFontMetricsF(font).boundingRect(text);
    const double margin = std::ceil(m_haloWidth) + 1.0;
    auto* label = new Rendered{QPixmap((box.size() * pixelRatio + QSizeF(2, 2) * margin * pixelRatio).toSize()), box.size()};
    label->pixmap.setDevicePixelRatio(pixelRatio);
    label->pixmap.fill(Qt::transparent);
    QPainterPath path;
    path.addText(QPointF(margin, margin) - box.topLeft(), font, text);
    QPainter painter(&label->pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.strokePath(path, QPen(m_halo, m_haloWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.fillPath(path, m_text);
    painter.end();
    m_cache.insert(key, label);
    return *label;
}

QSizeF HaloText::size(const QFont& font, const QString& text)
{
    return rendered(font, text, m_pixelRatio).size;
}

void HaloText::draw(QPainter& painter, const QPointF& center, const QFont& font, const QString& text)
{
    m_pixelRatio = painter.device()->devicePixelRatioF();
    const QPixmap& pixmap = rendered(font, text, m_pixelRatio).pixmap;
    const QSizeF size = pixmap.deviceIndependentSize();
    painter.drawPixmap(center - QPointF(size.width() / 2.0, size.height() / 2.0), pixmap);
}

} // namespace TerraGlide
