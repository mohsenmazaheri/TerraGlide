// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "osgearth/PlaceOverlay.h"

#include "terraglide/tiles/LabelPlacer.h"

#include <QPainter>

#include <algorithm>
#include <utility>

namespace TerraGlide {

PlaceOverlay::PlaceOverlay(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
}

void PlaceOverlay::setMarks(QList<PlaceMark> marks)
{
    m_marks = std::move(marks);
    update();
}

void PlaceOverlay::paintEvent(QPaintEvent*)
{
    constexpr double PoleHeight = 26.0;
    constexpr double InstrumentStrip = 78.0; // the host shows its instruments along the top edge
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    LabelPlacer placer(QRectF(rect()).adjusted(6, InstrumentStrip, -6, -6));
    const QPointF middle = rect().center(); // keep the glider itself free of labels
    placer.place(QRectF(middle.x() - width() * 0.11, middle.y() - height() * 0.2, width() * 0.22, height() * 0.36), 0.0);

    QFont font = this->font();
    for (const PlaceMark& mark : m_marks) {
        font.setPixelSize(mark.major ? 17 : mark.peak ? 14 : 13);
        font.setBold(mark.major || mark.peak);
        const QString text = mark.peak ? QStringLiteral("▲ ") + mark.text : mark.text;
        const QSizeF size = m_text.size(font, text);
        const QPointF center = mark.at - QPointF(0, PoleHeight + size.height() / 2);
        const QRectF box(center - QPointF(size.width() / 2, size.height() / 2), size);
        if (!placer.place(box, 7.0))
            continue;
        const double fade = std::clamp(1.35 - mark.distanceM / 30000.0, 0.55, 1.0);
        painter.setOpacity(fade);
        painter.setPen(QPen(QColor(255, 255, 255, 190), 1.4));
        painter.drawLine(mark.at, mark.at - QPointF(0, PoleHeight - 3));
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        painter.drawEllipse(mark.at, 2.6, 2.6);
        m_text.draw(painter, center, font, text);
    }
}

} // namespace TerraGlide
