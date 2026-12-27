// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapPlan.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QPushButton;

namespace TerraGlide::Demo {

/// Shows how large the map of a place is and asks whether to download it.
class DownloadDialog : public QDialog
{
    Q_OBJECT

public:
    DownloadDialog(const MapPlan& plan, qint64 freeBytes, QWidget* parent = nullptr);

    /// The plan with the user's choice about the extra buildings.
    [[nodiscard]] const MapPlan& plan() const { return m_plan; }

private:
    void showTotals();

    MapPlan m_plan;
    qint64 m_freeBytes;
    QCheckBox* m_buildings = nullptr;
    QLabel* m_total = nullptr;
    QLabel* m_disk = nullptr;
    QLabel* m_warning = nullptr;
    QPushButton* m_download = nullptr;
};

} // namespace TerraGlide::Demo
