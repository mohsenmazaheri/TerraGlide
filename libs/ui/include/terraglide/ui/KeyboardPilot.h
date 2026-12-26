// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QObject>
#include <QSet>

class QWidget;

namespace TerraGlide {

class FlightControlPanel;
class FlightController;

/// Flies with the keyboard while `window` is active: arrow keys move the joystick, Page Up or W climbs and
/// Page Down or S descends while held, + and - change the speed, Space pauses, Home restarts. Other keys
/// typed into sliders, number fields and lists keep their usual meaning there.
class KeyboardPilot : public QObject
{
    Q_OBJECT

public:
    KeyboardPilot(QWidget* window, FlightController& controller, FlightControlPanel& panel);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool handlePress(int key, bool repeated);
    bool handleRelease(int key);
    void moveStick();
    void moveClimb();

    QWidget* m_window;
    FlightController& m_controller;
    FlightControlPanel& m_panel;
    QSet<int> m_pressed;
};

} // namespace TerraGlide
