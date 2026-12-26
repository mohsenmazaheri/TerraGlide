// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QCoreApplication>
#include <QLocale>
#include <QString>

#include <utility>

namespace TerraGlide {

/// Locale-aware texts for the HUD and panels: digits, decimal separator and unit names follow the
/// current language (Persian digits and "متر" in Persian, "մ" in Armenian, "m" in English).
class LocalFormat
{
    Q_DECLARE_TR_FUNCTIONS(TerraGlide::LocalFormat)

public:
    explicit LocalFormat(QLocale locale = QLocale()) : m_locale(std::move(locale)) {}

    [[nodiscard]] QString latitude(double degrees) const;  ///< "35.69970° N"
    [[nodiscard]] QString longitude(double degrees) const; ///< "51.33800° E"
    [[nodiscard]] QString altitude(double metres) const;   ///< "2,500 m"
    [[nodiscard]] QString distance(double metres) const;   ///< "850 m", "3.4 km"
    [[nodiscard]] QString speed(double metresPerSecond) const; ///< "360 km/h"
    [[nodiscard]] QString verticalSpeed(double metresPerSecond) const; ///< "+1.5 m/s"
    [[nodiscard]] QString heading(double degrees) const;   ///< "045°"
    [[nodiscard]] QString factor(double value) const;      ///< "×5"

private:
    QLocale m_locale;
};

} // namespace TerraGlide
