// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/JoystickWidget.h"

#include "terraglide/ui/Theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {
constexpr int SpringMs = 220;
constexpr double KnobShare = 0.36; ///< knob radius relative to the pad radius
} // namespace

JoystickWidget::JoystickWidget(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("joystick"));
    setCursor(Qt::OpenHandCursor);
    m_spring.setDuration(SpringMs);
    m_spring.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_spring, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) { change(value.toPointF()); });
}

double JoystickWidget::travel() const
{
    const double radius = std::min(width(), height()) / 2.0 - 4.0;
    return radius * (1.0 - KnobShare);
}

void JoystickWidget::change(const QPointF& value)
{
    if (m_value == value)
        return;
    m_value = value;
    update();
    emit valueChanged(m_value);
}

void JoystickWidget::setValue(const QPointF& value)
{
    m_spring.stop();
    const double length = std::hypot(value.x(), value.y());
    change(length > 1.0 ? value / length : value);
}

void JoystickWidget::release()
{
    m_held = false;
    m_spring.stop();
    if (m_value.isNull())
        return;
    m_spring.setStartValue(m_value);
    m_spring.setEndValue(QPointF(0.0, 0.0));
    m_spring.start();
}

void JoystickWidget::moveTo(const QPointF& pixels)
{
    const QPointF offset = (pixels - QPointF(width() / 2.0, height() / 2.0)) / travel();
    setValue({offset.x(), -offset.y()});
}

void JoystickWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_held = true;
    setCursor(Qt::ClosedHandCursor);
    moveTo(event->position());
}

void JoystickWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_held)
        moveTo(event->position());
}

void JoystickWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    setCursor(Qt::OpenHandCursor);
    release();
}

void JoystickWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center(width() / 2.0, height() / 2.0);
    const double radius = std::min(width(), height()) / 2.0 - 4.0;

    QRadialGradient pad(center, radius);
    pad.setColorAt(0.0, Theme::Raised.darker(135));
    pad.setColorAt(1.0, Theme::Raised);
    painter.setPen(QPen(Theme::Line, 2.0));
    painter.setBrush(pad);
    painter.drawEllipse(center, radius, radius);
    painter.setPen(QPen(Theme::Line, 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(center, radius * 0.5, radius * 0.5);
    painter.drawLine(center - QPointF(radius * 0.74, 0), center + QPointF(radius * 0.74, 0));
    painter.drawLine(center - QPointF(0, radius * 0.74), center + QPointF(0, radius * 0.74));

    for (int i = 0; i < 4; ++i) { // arrows; the one the stick points to lights up
        const QPointF way[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
        const double push = std::max(0.0, m_value.x() * way[i].x() + m_value.y() * way[i].y());
        painter.save();
        painter.translate(center);
        painter.rotate(i * 90.0);
        QPainterPath arrow;
        arrow.moveTo(0, -radius * 0.92);
        arrow.lineTo(radius * 0.075, -radius * 0.80);
        arrow.lineTo(-radius * 0.075, -radius * 0.80);
        arrow.closeSubpath();
        QColor color = Theme::Muted;
        if (push > 0.15)
            color = Theme::Accent;
        painter.fillPath(arrow, color);
        painter.restore();
    }

    const QPointF knob = center + QPointF(m_value.x(), -m_value.y()) * travel();
    painter.setPen(QPen(Theme::Line.lighter(140), radius * 0.11, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(center, knob);
    const double knobRadius = radius * KnobShare;
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawEllipse(knob + QPointF(0, 3), knobRadius, knobRadius);
    QRadialGradient ball(knob - QPointF(knobRadius, knobRadius) * 0.35, knobRadius * 1.5);
    ball.setColorAt(0.0, Theme::Accent.lighter(130));
    ball.setColorAt(1.0, Theme::Accent.darker(m_held ? 140 : 120));
    painter.setBrush(ball);
    painter.drawEllipse(knob, knobRadius, knobRadius);
}

} // namespace TerraGlide
