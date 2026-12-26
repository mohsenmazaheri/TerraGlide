// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/i18n/LocalFormat.h"

#include "terraglide/geocore/Angles.h"

#include <cmath>

namespace TerraGlide {

namespace {
constexpr int CoordinateDecimals = 5; // about 1 m: a flying glider changes it all the time
constexpr double MpsToKmh = 3.6;
} // namespace

QString LocalFormat::latitude(double degrees) const
{
    //: Hemisphere suffixes after a latitude, e.g. 35.6997° N
    const QString hemisphere = degrees >= 0.0 ? tr("N") : tr("S");
    return tr("%1° %2").arg(m_locale.toString(std::abs(degrees), 'f', CoordinateDecimals), hemisphere);
}

QString LocalFormat::longitude(double degrees) const
{
    const QString hemisphere = degrees >= 0.0 ? tr("E") : tr("W");
    return tr("%1° %2").arg(m_locale.toString(std::abs(degrees), 'f', CoordinateDecimals), hemisphere);
}

QString LocalFormat::altitude(double metres) const
{
    //: Altitude in metres
    return tr("%1 m").arg(m_locale.toString(std::lround(metres)));
}

QString LocalFormat::distance(double metres) const
{
    if (metres < 995.0)
        return tr("%1 m").arg(m_locale.toString(std::round(metres / 10.0) * 10.0, 'f', 0));
    return tr("%1 km").arg(m_locale.toString(metres / 1000.0, 'f', metres < 9950.0 ? 1 : 0));
}

QString LocalFormat::speed(double metresPerSecond) const
{
    //: Speed in kilometres per hour
    return tr("%1 km/h").arg(m_locale.toString(std::lround(metresPerSecond * MpsToKmh)));
}

QString LocalFormat::verticalSpeed(double metresPerSecond) const
{
    const double rounded = std::round(metresPerSecond * 10.0) / 10.0;
    const QString sign = rounded > 0.0 ? QStringLiteral("+") : rounded < 0.0 ? QStringLiteral("\u2212") : QString();
    //: Climb or sink rate in metres per second
    QString number = sign + m_locale.toString(std::abs(rounded), 'f', 1);
    if (m_locale.textDirection() == Qt::RightToLeft && !sign.isEmpty()) // keep the sign left of the digits
        number = QChar(0x2066) + number + QChar(0x2069);
    return tr("%1 m/s").arg(number);
}

QString LocalFormat::factor(double value) const
{
    return QStringLiteral("\u00D7") + m_locale.toString(value, 'g', 3);
}

QString LocalFormat::heading(double degrees) const
{
    const long value = std::lround(normalizeDegrees360(degrees)) % 360;
    QString digits = m_locale.toString(value);
    const QString zero = m_locale.zeroDigit();
    while (digits.size() < 3 * zero.size())
        digits.prepend(zero);
    return tr("%1°").arg(digits);
}

} // namespace TerraGlide
