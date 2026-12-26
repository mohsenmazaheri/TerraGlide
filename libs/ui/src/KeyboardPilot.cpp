// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/KeyboardPilot.h"

#include "terraglide/sim/FlightController.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/JoystickWidget.h"

#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>

namespace TerraGlide {

namespace {

constexpr double StickShare = 0.75; ///< keys do not push the stick all the way

bool isArrow(int key)
{
    return key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
}

/// Page Up or W = +1, Page Down or S = -1, anything else = 0.
int climbOf(const QKeyEvent& event)
{
    switch (event.key()) {
    case Qt::Key_PageUp:
    case Qt::Key_W: return 1;
    case Qt::Key_PageDown:
    case Qt::Key_S: return -1;
    default: break;
    }
#ifdef Q_OS_WIN // the same keys with a Persian or Armenian layout, where they type other letters
    if (event.key() > 0x7F && event.key() < Qt::Key_Escape)
        return event.nativeVirtualKey() == 'W' ? 1 : event.nativeVirtualKey() == 'S' ? -1 : 0;
#endif
    return 0;
}

bool usesKeysItself(const QWidget* widget)
{
    return qobject_cast<const QAbstractSlider*>(widget) || qobject_cast<const QAbstractSpinBox*>(widget) ||
           qobject_cast<const QComboBox*>(widget) || qobject_cast<const QLineEdit*>(widget);
}

} // namespace

KeyboardPilot::KeyboardPilot(QWidget* window, FlightController& controller, FlightControlPanel& panel)
    : QObject(window), m_window(window), m_controller(controller), m_panel(panel)
{
    qApp->installEventFilter(this);
}

bool KeyboardPilot::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::WindowDeactivate && watched == m_window) {
        if (!m_pressed.isEmpty()) { // the releases will go to another window
            m_pressed.clear();
            moveStick();
            moveClimb();
        }
        return false;
    }
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return false;
    const auto* widget = qobject_cast<const QWidget*>(watched);
    if (!widget || widget->window() != m_window)
        return false;
    const auto* key = static_cast<QKeyEvent*>(event);
    if (key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;
    const int climb = climbOf(*key);
    const int code = climb > 0 ? Qt::Key_PageUp : climb < 0 ? Qt::Key_PageDown : key->key();
    if (event->type() == QEvent::KeyRelease)
        return !key->isAutoRepeat() && handleRelease(code);
    if (usesKeysItself(widget) && !(climb != 0 && qobject_cast<const QAbstractSlider*>(widget)))
        return false; // sliders use Page Up and Down too, but a pilot expects to climb
    if (key->key() == Qt::Key_Space && qobject_cast<const QAbstractButton*>(widget))
        return false; // Space presses the focused button
    return handlePress(code, key->isAutoRepeat());
}

bool KeyboardPilot::handlePress(int key, bool repeated)
{
    if (isArrow(key)) {
        if (!repeated) {
            m_pressed.insert(key);
            moveStick();
        }
        return true;
    }
    if (key == Qt::Key_PageUp || key == Qt::Key_PageDown) {
        if (!repeated) {
            m_pressed.insert(key);
            moveClimb();
        }
        return true;
    }
    switch (key) {
    case Qt::Key_Plus:
    case Qt::Key_Equal: m_panel.speedSlider()->triggerAction(QAbstractSlider::SliderSingleStepAdd); return true;
    case Qt::Key_Minus: m_panel.speedSlider()->triggerAction(QAbstractSlider::SliderSingleStepSub); return true;
    case Qt::Key_Space:
        if (!repeated)
            m_controller.setPaused(!m_controller.state().paused);
        return true;
    case Qt::Key_Home:
        if (!repeated)
            emit m_panel.restartRequested();
        return true;
    default: return false;
    }
}

bool KeyboardPilot::handleRelease(int key)
{
    if (!m_pressed.remove(key))
        return false;
    if (isArrow(key))
        moveStick();
    else
        moveClimb();
    return true;
}

void KeyboardPilot::moveClimb()
{
    m_panel.setClimb((m_pressed.contains(Qt::Key_PageUp) ? 1.0 : 0.0) - (m_pressed.contains(Qt::Key_PageDown) ? 1.0 : 0.0));
}

void KeyboardPilot::moveStick()
{
    const auto axis = [this](int plus, int minus) {
        return (m_pressed.contains(plus) ? StickShare : 0.0) - (m_pressed.contains(minus) ? StickShare : 0.0);
    };
    const QPointF stick(axis(Qt::Key_Right, Qt::Key_Left), axis(Qt::Key_Up, Qt::Key_Down));
    if (stick.isNull())
        m_panel.joystick()->release();
    else
        m_panel.joystick()->setValue(stick);
}

} // namespace TerraGlide
