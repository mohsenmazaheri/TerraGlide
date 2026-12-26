// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QWidget>

class QGridLayout;
class QLabel;
class QPushButton;
class QSlider;

namespace TerraGlide {

class FlightController;
class JoystickWidget;

/// Joystick, sliders and buttons that fly the paraglider: speed, lift (rising air or motor), wind speed
/// and direction, simulation speed, start/pause and restart.
class FlightControlPanel : public QWidget
{
    Q_OBJECT

public:
    /// `controller` must outlive the panel.
    explicit FlightControlPanel(FlightController& controller, QWidget* parent = nullptr);

    [[nodiscard]] JoystickWidget* joystick() const { return m_joystick; }
    [[nodiscard]] QSlider* speedSlider() const { return m_speed.slider; }
    [[nodiscard]] QSlider* liftSlider() const { return m_lift.slider; }
    [[nodiscard]] QSlider* windSpeedSlider() const { return m_windSpeed.slider; }
    [[nodiscard]] QSlider* windDirectionSlider() const { return m_windDirection.slider; }
    [[nodiscard]] QSlider* timeSlider() const { return m_time.slider; }
    [[nodiscard]] QPushButton* pauseButton() const { return m_pause; }

    /// Sliders back to their start values, stick released.
    void resetControls();

signals:
    void restartRequested();

protected:
    void changeEvent(QEvent* event) override;

private:
    struct Row
    {
        QLabel* caption = nullptr;
        QSlider* slider = nullptr;
        QLabel* value = nullptr;
    };

    Row addRow(QGridLayout* grid, int row, int minimum, int maximum, int start, int step);
    void applyControls();
    void updatePauseButton();
    void retranslate();

    FlightController& m_controller;
    JoystickWidget* m_joystick = nullptr;
    Row m_speed;         ///< km/h
    Row m_lift;          ///< tenths of m/s
    Row m_windSpeed;     ///< km/h
    Row m_windDirection; ///< degrees
    Row m_time;          ///< factor
    QPushButton* m_pause = nullptr;
    QPushButton* m_restart = nullptr;
};

} // namespace TerraGlide
