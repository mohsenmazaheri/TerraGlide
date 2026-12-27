// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MapText.h"

#include <algorithm>
#include <cmath>
#include <QCoreApplication>
#include <QLocale>
#include <QPushButton>
#include <QStyle>

namespace TerraGlide::Demo {

QString sizeText(quint64 bytes)
{
    constexpr double Megabyte = 1e6;
    constexpr double Gigabyte = 1e9;
    const auto value = static_cast<double>(bytes);
    if (value >= Gigabyte)
        return QCoreApplication::translate("MapText", "%1 GB")
            .arg(QLocale().toString(value / Gigabyte, 'f', 1));
    if (value < Megabyte && bytes > 0)
        return QCoreApplication::translate("MapText", "less than 1 MB");
    return QCoreApplication::translate("MapText", "%1 MB")
        .arg(QLocale().toString(std::llround(value / Megabyte)));
}

QString failureText(MapService::Failure failure)
{
    switch (failure) {
    case MapService::Failure::Network:
        return QCoreApplication::translate(
            "MapText", "The download does not work. Check the internet connection and try again.");
    case MapService::Failure::NoData:
        return QCoreApplication::translate("MapText", "There is no free map for this place.");
    case MapService::Failure::Disk:
        return QCoreApplication::translate(
            "MapText",
            "There is not enough free disk space. Remove maps that you no longer need and try again.");
    case MapService::Failure::Other:
        break;
    }
    return QCoreApplication::translate("MapText", "The map could not be made.");
}

void makePrimary(QPushButton* button)
{
    button->setObjectName(QStringLiteral("primary"));
    button->style()->unpolish(button); // reads the colours for the new name
    button->style()->polish(button);
}

} // namespace TerraGlide::Demo
