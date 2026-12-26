// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/tiles/HaloText.h"

#include <QList>
#include <QPointF>
#include <QString>
#include <QWidget>

namespace TerraGlide {

class LabelPlacer;

struct PlaceMark
{
    QPointF at;        ///< widget pixels
    QString text;
    double distanceM = 0.0;
    bool major = false; ///< city or town
    bool peak = false;
    bool marked = false; ///< what the user searched for: always shown, with a pin
};

/// Transparent layer over the 3D view that writes the place names. Painted by Qt, so Persian and Armenian
/// are shaped correctly; lets the mouse through. Offer the most important places first.
class PlaceOverlay final : public QWidget
{
    Q_OBJECT

public:
    explicit PlaceOverlay(QWidget* parent);
    void setMarks(QList<PlaceMark> marks);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void paintPin(QPainter& painter, LabelPlacer& placer, const PlaceMark& mark);

    QList<PlaceMark> m_marks;
    HaloText m_text{Qt::white, QColor(18, 26, 38, 215), 3.6};
};

} // namespace TerraGlide
