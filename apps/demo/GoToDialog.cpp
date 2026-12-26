// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "GoToDialog.h"

#include "terraglide/sim/FlightController.h"

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QPushButton>

namespace TerraGlide::Demo {

GoToDialog::GoToDialog(const GeoBounds& bounds, const GeoPoint& current, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Go to a GPS position"));
    const auto field = [this](double minimum, double maximum, int decimals, double step, double value) {
        auto* input = new QDoubleSpinBox(this);
        input->setRange(minimum, maximum);
        input->setDecimals(decimals);
        input->setSingleStep(step);
        input->setValue(value);
        input->setMinimumWidth(170);
        return input;
    };
    m_latitude = field(bounds.south, bounds.north, 5, 0.01, current.latitudeDeg);
    m_longitude = field(bounds.west, bounds.east, 5, 0.01, current.longitudeDeg);
    m_altitude = field(0.0, FlightController::MaximumAltitudeM, 0, 100.0, current.altitudeM);

    auto* buttons = new QDialogButtonBox(this);
    auto* go = buttons->addButton(tr("Go"), QDialogButtonBox::AcceptRole);
    go->setObjectName(QStringLiteral("primary"));
    buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* form = new QFormLayout(this);
    form->setContentsMargins(20, 18, 20, 16);
    form->setSpacing(12);
    form->addRow(tr("Latitude"), m_latitude);
    form->addRow(tr("Longitude"), m_longitude);
    form->addRow(tr("Altitude (m)"), m_altitude);
    form->addRow(buttons);
}

GeoPoint GoToDialog::position() const
{
    return {m_latitude->value(), m_longitude->value(), m_altitude->value()};
}

} // namespace TerraGlide::Demo
