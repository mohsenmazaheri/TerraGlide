// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QPointF>
#include <QVariantAnimation>
#include <QWidget>

namespace TerraGlide {

/// A round on-screen joystick. x: -1 left to +1 right; y: -1 pulled back (down) to +1 pushed forward
/// (up). Springs back to the centre when released. Never mirrored: left stays left in Persian too.
class JoystickWidget : public QWidget
{
    Q_OBJECT

public:
    explicit JoystickWidget(QWidget* parent = nullptr);

    [[nodiscard]] QPointF value() const { return m_value; }
    [[nodiscard]] bool isHeld() const { return m_held; }

    /// Moves the stick (clamped to the unit circle) and stops the spring.
    void setValue(const QPointF& value);
    /// Lets go: the stick returns to the centre.
    void release();

    [[nodiscard]] QSize sizeHint() const override { return {190, 190}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {150, 150}; }

signals:
    void valueChanged(const QPointF& value);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] double travel() const; ///< pixels from the centre to full deflection
    void moveTo(const QPointF& pixels);
    void change(const QPointF& value);

    QPointF m_value;
    bool m_held = false;
    QVariantAnimation m_spring;
};

} // namespace TerraGlide
