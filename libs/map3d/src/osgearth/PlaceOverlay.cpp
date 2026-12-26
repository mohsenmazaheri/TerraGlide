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

/// A tall pin that stands out from the buildings around it.
void PlaceOverlay::paintPin(QPainter& painter, LabelPlacer& placer, const PlaceMark& mark)
{
    constexpr double Height = 74.0;
    const QColor accent(0xFF, 0x6B, 0x35);
    QFont font = this->font();
    font.setPixelSize(16);
    font.setBold(true);
    const QSizeF size = m_text.size(font, mark.text);
    const QPointF top = mark.at - QPointF(0, Height);
    const QRectF box(top.x() - size.width() / 2 - 10, top.y() - size.height() - 6, size.width() + 20, size.height() + 6);
    placer.place(box, 4.0);
    painter.setOpacity(1.0);
    painter.setPen(QPen(QColor(18, 26, 38, 150), 5.0, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(mark.at, top);
    painter.setPen(QPen(accent, 2.6, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(mark.at, top);
    painter.setPen(QPen(Qt::white, 1.6));
    painter.setBrush(accent);
    painter.drawEllipse(mark.at, 4.5, 4.5);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(box, 7, 7);
    painter.setFont(font);
    painter.setPen(QColor(0x1B, 0x12, 0x0C));
    painter.drawText(box, Qt::AlignCenter, mark.text);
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
        if (mark.marked) {
            paintPin(painter, placer, mark);
            continue;
        }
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
