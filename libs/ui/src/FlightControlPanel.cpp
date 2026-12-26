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

#include <algorithm>
#include <cmath>

namespace TerraGlide {

namespace {
constexpr int StartSpeedKmh = 40;
constexpr double HighestM = 3000.0;
} // namespace

FlightControlPanel::FlightControlPanel(FlightController& controller, QWidget* parent)
    : QWidget(parent), m_controller(controller)
{
    m_joystick = new JoystickWidget(this);
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(5);
    grid->setColumnStretch(1, 1);
    m_height = addRow(grid, 0, 0, HeightSteps, 0, 10);
    m_speed = addRow(grid, 1, 22, 90, StartSpeedKmh, 2);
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

    m_climbButton = addClimbButton(1.0);
    m_descendButton = addClimbButton(-1.0);
    auto* climbing = new QVBoxLayout();
    climbing->setSpacing(8);
    climbing->addStretch();
    climbing->addWidget(m_climbButton);
    climbing->addWidget(m_descendButton);
    climbing->addStretch();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(16);
    layout->addWidget(m_joystick, 0, Qt::AlignVCenter);
    layout->addLayout(climbing);
    layout->addLayout(grid, 1);

    connect(m_joystick, &JoystickWidget::valueChanged, this, &FlightControlPanel::applyControls);
    connect(m_pause, &QPushButton::clicked, this, [this] { m_controller.setPaused(!m_controller.state().paused); });
    connect(m_restart, &QPushButton::clicked, this, &FlightControlPanel::restartRequested);
    connect(m_height.slider, &QSlider::valueChanged, this, [this](int value) { m_controller.setTargetHeight(heightAt(value)); });
    connect(&m_controller, &FlightController::stateChanged, this, &FlightControlPanel::applyState);
    retranslate();
    applyControls();
    applyState();
}

double FlightControlPanel::heightAt(int sliderValue)
{
    return FlightController::MinimumClearanceM *
           std::pow(HighestM / FlightController::MinimumClearanceM, static_cast<double>(sliderValue) / HeightSteps);
}

int FlightControlPanel::sliderValueFor(double heightM)
{
    const double height = std::clamp(heightM, FlightController::MinimumClearanceM, HighestM);
    return static_cast<int>(std::lround(HeightSteps * std::log(height / FlightController::MinimumClearanceM) /
                                        std::log(HighestM / FlightController::MinimumClearanceM)));
}

QPushButton* FlightControlPanel::addClimbButton(double climb)
{
    auto* button = new QPushButton(this);
    button->setObjectName(QStringLiteral("climb"));
    button->setFocusPolicy(Qt::NoFocus); // the keyboard keeps flying
    connect(button, &QPushButton::pressed, this, [this, climb] { setClimb(climb); });
    connect(button, &QPushButton::released, this, [this] { setClimb(0.0); });
    return button;
}

void FlightControlPanel::setClimb(double climb)
{
    m_climb = climb;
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
    m_climb = 0.0;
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
    controls.climb = m_climb;
    m_controller.setControls(controls);
    m_controller.setWind({m_windSpeed.slider->value() / 3.6, static_cast<double>(m_windDirection.slider->value())});
    m_controller.setTimeScale(m_time.slider->value());

    const LocalFormat format{QLocale()};
    m_speed.value->setText(format.speed(controls.airspeedMps));
    m_windSpeed.value->setText(format.speed(m_windSpeed.slider->value() / 3.6));
    m_windDirection.value->setText(format.heading(m_windDirection.slider->value()));
    m_time.value->setText(format.factor(m_time.slider->value()));
}

void FlightControlPanel::applyState()
{
    updatePauseButton();
    const double height = m_controller.targetHeight();
    if (!m_height.slider->isSliderDown()) { // the hand on the slider wins
        const QSignalBlocker quiet(m_height.slider);
        m_height.slider->setValue(sliderValueFor(height));
    }
    showHeight(height);
}

void FlightControlPanel::showHeight(double heightM)
{
    const QString text = LocalFormat{QLocale()}.altitude(heightM);
    if (m_height.value->text() != text)
        m_height.value->setText(text);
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
    m_height.caption->setText(tr("Height"));
    m_height.caption->setToolTip(tr("Height above the ground: the glider flies there and stays there"));
    m_height.slider->setToolTip(m_height.caption->toolTip());
    m_climbButton->setText(QStringLiteral("▲\n") + tr("Up"));
    m_climbButton->setAccessibleName(tr("Climb"));
    m_climbButton->setToolTip(tr("Climb while held (Page Up or W)"));
    m_descendButton->setText(tr("Down") + QStringLiteral("\n▼"));
    m_descendButton->setAccessibleName(tr("Descend"));
    m_descendButton->setToolTip(tr("Descend while held (Page Down or S)"));
    m_windSpeed.caption->setText(tr("Wind"));
    m_windDirection.caption->setText(tr("Wind from"));
    m_time.caption->setText(tr("Time"));
    for (const Row* row : {&m_height, &m_speed, &m_windSpeed, &m_windDirection, &m_time})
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
        applyState();
    }
    QWidget::changeEvent(event);
}

} // namespace TerraGlide
