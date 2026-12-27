// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapService.h"

#include <QDialog>

class QLabel;
class QListWidget;
class QPushButton;

namespace TerraGlide::Demo {

/// The downloaded maps with their sizes; the user ticks those to remove.
class ManageMapsDialog : public QDialog
{
    Q_OBJECT

public:
    ManageMapsDialog(MapService& service, const QString& language, QWidget* parent = nullptr);

signals:
    /// The user agreed: these maps and, if chosen, the AI helper go.
    void removeRequested(const QStringList& maps, bool ai);

public slots:
    void refresh();

private:
    void updateSelection();
    void confirm();

    MapService& m_service;
    QString m_language;
    QListWidget* m_list = nullptr;
    QLabel* m_summary = nullptr;
    QLabel* m_free = nullptr;
    QPushButton* m_remove = nullptr;
};

} // namespace TerraGlide::Demo
