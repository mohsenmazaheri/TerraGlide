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
    if (event->type() == QEvent::KeyRelease)
        return !key->isAutoRepeat() && handleRelease(key->key());
    if (usesKeysItself(widget))
        return false;
    if (key->key() == Qt::Key_Space && qobject_cast<const QAbstractButton*>(widget))
        return false; // Space presses the focused button
    return handlePress(key->key(), key->isAutoRepeat());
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
    switch (key) {
    case Qt::Key_Plus:
    case Qt::Key_Equal: m_panel.speedSlider()->triggerAction(QAbstractSlider::SliderSingleStepAdd); return true;
    case Qt::Key_Minus: m_panel.speedSlider()->triggerAction(QAbstractSlider::SliderSingleStepSub); return true;
    case Qt::Key_PageUp: m_panel.liftSlider()->triggerAction(QAbstractSlider::SliderSingleStepAdd); return true;
    case Qt::Key_PageDown: m_panel.liftSlider()->triggerAction(QAbstractSlider::SliderSingleStepSub); return true;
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
    moveStick();
    return true;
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
