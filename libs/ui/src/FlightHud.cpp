// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/FlightHud.h"

#include "terraglide/i18n/LocalFormat.h"
#include "terraglide/ui/Theme.h"

#include <QEvent>
#include <QFontMetricsF>
#include <QPainter>
#include <QStringList>

#include <algorithm>

namespace TerraGlide {

namespace {
constexpr int CellWidth = 126;
constexpr int CellsHeight = 58;
constexpr int NoteHeight = 26;
} // namespace

FlightHud::FlightHud(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("hud"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    refresh();
}

QSize FlightHud::sizeHint() const
{
    return {CellWidth * 5, CellsHeight + NoteHeight + 6};
}

void FlightHud::setState(const SimulationState& state)
{
    m_state = state;
    refresh();
}

QString FlightHud::text() const
{
    QStringList parts;
    for (const Cell& cell : m_cells)
        parts.append(cell.caption + QLatin1Char(' ') + cell.value);
    if (!m_note.isEmpty())
        parts.append(m_note);
    return parts.join(QStringLiteral("  "));
}

void FlightHud::refresh()
{
    const LocalFormat format{QLocale()};
    m_cells = {
        {tr("Speed"), format.speed(m_state.speedMps)},
        {tr("Altitude"), format.altitude(m_state.position.altitudeM)},
        {tr("Above ground"), m_state.heightAboveGroundM ? format.altitude(*m_state.heightAboveGroundM) : QStringLiteral("—")},
        {tr("Climb"), format.verticalSpeed(m_state.verticalSpeedMps)},
        {tr("Heading"), format.heading(m_state.headingDeg)},
    };
    m_note = m_state.paused ? tr("Paused") : m_state.atMapEdge ? tr("Edge of the map: turn around") : QString();
    update();
}

void FlightHud::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        refresh();
    QWidget::changeEvent(event);
}

void FlightHud::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    QColor back = Theme::Panel;
    back.setAlpha(205);
    painter.setPen(Qt::NoPen);
    painter.setBrush(back);
    painter.drawRoundedRect(QRect(0, 0, width(), CellsHeight), 10, 10);

    const double cellWidth = static_cast<double>(width()) / static_cast<double>(m_cells.size());
    const bool mirrored = layoutDirection() == Qt::RightToLeft;
    QFont small = font();
    small.setPixelSize(12);
    QFont large = font();
    large.setPixelSize(19);
    large.setBold(true);
    for (qsizetype i = 0; i < m_cells.size(); ++i) {
        const auto column = static_cast<double>(mirrored ? m_cells.size() - 1 - i : i);
        const QRectF cell(column * cellWidth, 0, cellWidth, CellsHeight);
        if (column > 0) {
            painter.setPen(QPen(Theme::Line, 1));
            painter.drawLine(cell.topLeft() + QPointF(0, 12), cell.bottomLeft() - QPointF(0, 12));
        }
        painter.setFont(small);
        painter.setPen(Theme::Muted);
        painter.drawText(cell.adjusted(2, 8, -2, 0), Qt::AlignHCenter | Qt::AlignTop, m_cells[i].caption);
        QFont value = large; // long units (Persian) shrink to fit their cell
        const double wide = QFontMetricsF(large).horizontalAdvance(m_cells[i].value);
        if (wide > cellWidth - 14.0)
            value.setPixelSize(std::max(12, static_cast<int>(large.pixelSize() * (cellWidth - 14.0) / wide)));
        painter.setFont(value);
        painter.setPen(Theme::Text);
        painter.drawText(cell.adjusted(2, 0, -2, -7), Qt::AlignHCenter | Qt::AlignBottom, m_cells[i].value);
    }

    if (!m_note.isEmpty()) {
        QFont bold = font();
        bold.setPixelSize(13);
        bold.setBold(true);
        painter.setFont(bold);
        const double wide = painter.fontMetrics().horizontalAdvance(m_note) + 28.0;
        const QRectF chip((width() - wide) / 2.0, CellsHeight + 6, wide, NoteHeight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::Accent);
        painter.drawRoundedRect(chip, NoteHeight / 2.0, NoteHeight / 2.0);
        painter.setPen(QColor(0x1B, 0x12, 0x0C));
        painter.drawText(chip, Qt::AlignCenter, m_note);
    }
}

} // namespace TerraGlide
