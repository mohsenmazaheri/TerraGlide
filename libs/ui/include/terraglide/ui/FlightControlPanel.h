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

/// Joystick, sliders and buttons that fly the paraglider: climb and descend, height above the ground,
/// speed, wind speed and direction, simulation speed, start/pause and restart.
class FlightControlPanel : public QWidget
{
    Q_OBJECT

public:
    /// `controller` must outlive the panel.
    explicit FlightControlPanel(FlightController& controller, QWidget* parent = nullptr);

    [[nodiscard]] JoystickWidget* joystick() const { return m_joystick; }
    [[nodiscard]] QSlider* speedSlider() const { return m_speed.slider; }
    /// 0 to HeightSteps, finer near the ground: see heightAt().
    [[nodiscard]] QSlider* heightSlider() const { return m_height.slider; }
    [[nodiscard]] QPushButton* climbButton() const { return m_climbButton; }
    [[nodiscard]] QPushButton* descendButton() const { return m_descendButton; }
    [[nodiscard]] QSlider* windSpeedSlider() const { return m_windSpeed.slider; }
    [[nodiscard]] QSlider* windDirectionSlider() const { return m_windDirection.slider; }
    [[nodiscard]] QSlider* timeSlider() const { return m_time.slider; }
    [[nodiscard]] QPushButton* pauseButton() const { return m_pause; }

    static constexpr int HeightSteps = 1000;
    [[nodiscard]] static double heightAt(int sliderValue);
    [[nodiscard]] static int sliderValueFor(double heightM);

    /// Climbs (+1) or descends (-1) until it is set to 0, like holding one of the buttons.
    void setClimb(double climb);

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
    QPushButton* addClimbButton(double climb);
    void applyControls();
    void applyState();
    void showHeight(double heightM);
    void updatePauseButton();
    void retranslate();

    FlightController& m_controller;
    JoystickWidget* m_joystick = nullptr;
    Row m_speed;         ///< km/h
    Row m_height;        ///< above the ground
    Row m_windSpeed;     ///< km/h
    Row m_windDirection; ///< degrees
    Row m_time;          ///< factor
    QPushButton* m_climbButton = nullptr;
    QPushButton* m_descendButton = nullptr;
    double m_climb = 0.0;
    QPushButton* m_pause = nullptr;
    QPushButton* m_restart = nullptr;
};

} // namespace TerraGlide
