// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/FlightControlPanel.h"

#include "terraglide/i18n/LocalFormat.h"
#include "terraglide/sim/FlightController.h"
#include "terraglide/ui/JoystickWidget.h"

#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>

#include <cmath>

namespace TerraGlide {

namespace {
constexpr int StartSpeedKmh = 40;
constexpr int StartLiftTenths = 11;
} // namespace

FlightControlPanel::FlightControlPanel(FlightController& controller, QWidget* parent)
    : QWidget(parent), m_controller(controller)
{
    m_joystick = new JoystickWidget(this);
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(5);
    grid->setColumnStretch(1, 1);
    m_speed = addRow(grid, 0, 22, 90, StartSpeedKmh, 2);
    m_lift = addRow(grid, 1, 0, 80, StartLiftTenths, 5);
    m_windSpeed = addRow(grid, 2, 0, 40, 0, 2);
    m_windDirection = addRow(grid, 3, 0, 359, 0, 15);
    m_time = addRow(grid, 4, static_cast<int>(FlightController::MinimumTimeScale),
                    static_cast<int>(FlightController::MaximumTimeScale), 1, 1);

    m_pause = new QPushButton(this);
    m_pause->setObjectName(QStringLiteral("primary"));
    m_restart = new QPushButton(this);
    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    buttons->setContentsMargins(0, 6, 0, 0);
    buttons->addWidget(m_pause, 1);
    buttons->addWidget(m_restart, 1);
    grid->addLayout(buttons, 5, 0, 1, 3);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(16);
    layout->addWidget(m_joystick, 0, Qt::AlignVCenter);
    layout->addLayout(grid, 1);

    connect(m_joystick, &JoystickWidget::valueChanged, this, &FlightControlPanel::applyControls);
    connect(m_pause, &QPushButton::clicked, this, [this] { m_controller.setPaused(!m_controller.state().paused); });
    connect(m_restart, &QPushButton::clicked, this, &FlightControlPanel::restartRequested);
    connect(&m_controller, &FlightController::stateChanged, this, &FlightControlPanel::updatePauseButton);
    retranslate();
    applyControls();
}

FlightControlPanel::Row FlightControlPanel::addRow(QGridLayout* grid, int row, int minimum, int maximum, int start,
                                                   int step)
{
    Row result;
    result.caption = new QLabel(this);
    result.caption->setObjectName(QStringLiteral("caption"));
    result.slider = new QSlider(Qt::Horizontal, this);
    result.slider->setRange(minimum, maximum);
    result.slider->setValue(start);
    result.slider->setSingleStep(step);
    result.slider->setPageStep(step * 4);
    result.slider->setMinimumWidth(110);
    result.value = new QLabel(this);
    result.value->setObjectName(QStringLiteral("value"));
    result.value->setMinimumWidth(82);
    grid->addWidget(result.caption, row, 0);
    grid->addWidget(result.slider, row, 1);
    grid->addWidget(result.value, row, 2);
    connect(result.slider, &QSlider::valueChanged, this, &FlightControlPanel::applyControls);
    return result;
}

void FlightControlPanel::resetControls()
{
    m_speed.slider->setValue(StartSpeedKmh);
    m_lift.slider->setValue(StartLiftTenths);
    m_windSpeed.slider->setValue(0);
    m_windDirection.slider->setValue(0);
    m_time.slider->setValue(1);
    m_joystick->release();
}

void FlightControlPanel::applyControls()
{
    if (!m_restart) // still being built
        return;
    FlightControls controls;
    controls.turn = m_joystick->value().x();
    controls.pitch = m_joystick->value().y();
    controls.airspeedMps = m_speed.slider->value() / 3.6;
    controls.liftMps = m_lift.slider->value() / 10.0;
    m_controller.setControls(controls);
    m_controller.setWind({m_windSpeed.slider->value() / 3.6, static_cast<double>(m_windDirection.slider->value())});
    m_controller.setTimeScale(m_time.slider->value());

    const LocalFormat format{QLocale()};
    m_speed.value->setText(format.speed(controls.airspeedMps));
    m_lift.value->setText(format.verticalSpeed(controls.liftMps));
    m_windSpeed.value->setText(format.speed(m_windSpeed.slider->value() / 3.6));
    m_windDirection.value->setText(format.heading(m_windDirection.slider->value()));
    m_time.value->setText(format.factor(m_time.slider->value()));
}

void FlightControlPanel::updatePauseButton()
{
    const QString text = m_controller.state().paused ? tr("Continue") : tr("Pause");
    if (m_pause->text() != text)
        m_pause->setText(text);
}

void FlightControlPanel::retranslate()
{
    m_speed.caption->setText(tr("Speed"));
    m_lift.caption->setText(tr("Lift"));
    m_lift.caption->setToolTip(tr("Rising air or motor thrust"));
    m_lift.slider->setToolTip(m_lift.caption->toolTip());
    m_windSpeed.caption->setText(tr("Wind"));
    m_windDirection.caption->setText(tr("Wind from"));
    m_time.caption->setText(tr("Time"));
    for (const Row* row : {&m_speed, &m_lift, &m_windSpeed, &m_windDirection, &m_time})
        row->slider->setAccessibleName(row->caption->text());
    m_restart->setText(tr("Restart"));
    m_joystick->setAccessibleName(tr("Joystick"));
    m_joystick->setToolTip(tr("Left and right turn, forward dives, back climbs"));
    updatePauseButton();
}

void FlightControlPanel::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
        applyControls();
    }
    QWidget::changeEvent(event);
}

} // namespace TerraGlide
