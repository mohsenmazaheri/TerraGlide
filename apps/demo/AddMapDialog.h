// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapService.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;

namespace TerraGlide::Demo {

/// Adds a city or region to the maps: search, choose, see the size, download. The window can stay open while
/// the user goes on flying.
class AddMapDialog : public QDialog
{
    Q_OBJECT

public:
    AddMapDialog(MapService& service, const QString& language, QWidget* parent = nullptr);
    ~AddMapDialog() override;

    void setSearchText(const QString& text);
    void search();

signals:
    void mapInstalled(const QString& id);

protected:
    void reject() override;

private:
    enum class Task
    {
        None,
        Search,
        Plan,
        Install,
        InstallAi,
    };
    void setTask(Task task);
    void showStatus(const QString& text, bool warning = false);
    void showPlaces(const QList<MapArea>& places, int suggested);
    void placeChosen();
    void askForDownload(const MapPlan& plan);
    void showProgress(BuildStep step, double done);
    void askForAi();
    void updateButtons();

    MapService& m_service;
    QString m_language;
    Task m_task = Task::None;
    QList<MapArea> m_places;

    QLineEdit* m_text = nullptr;
    QPushButton* m_search = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_sizeLabel = nullptr;
    QComboBox* m_size = nullptr;
    QLabel* m_status = nullptr;
    QProgressBar* m_progress = nullptr;
    QPushButton* m_ai = nullptr;
    QPushButton* m_next = nullptr;
    QPushButton* m_close = nullptr;
};

} // namespace TerraGlide::Demo
