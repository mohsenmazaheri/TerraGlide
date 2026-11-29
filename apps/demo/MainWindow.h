// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/sim/SimulationState.h"

#include <QMainWindow>

class QAction;
class QActionGroup;
class QDoubleSpinBox;
class QLabel;
class QMenu;
class QPushButton;
class QToolBar;

namespace TerraGlide {
class MapSimWidget;
}

namespace TerraGlide::Demo {

/// Demo shell around MapSimWidget: menus (camera mode, language, about) and a "go to" bar for the
/// GPS position (latitude, longitude, altitude).
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(LanguageManager& languages, QWidget* parent = nullptr);

    [[nodiscard]] MapSimWidget* mapSim() const { return m_mapSim; }
    void showStatus(const QString& message);
    [[nodiscard]] QString statusText() const;

    /// Loads a data catalog into the map; problems are reported in the status bar. Returns false if
    /// the catalog itself could not be read (missing data files still return true).
    bool openCatalog(const QString& catalogFile, const QString& dataRoot);

protected:
    void changeEvent(QEvent* event) override;

private:
    void createActions();
    void createGoToBar();
    void retranslate();
    void goToEnteredPosition();
    void showAbout();
    void syncPositionFields(const SimulationState& state);

    LanguageManager& m_languages;
    MapSimWidget* m_mapSim = nullptr;

    QMenu* m_fileMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_cameraMenu = nullptr;
    QMenu* m_languageMenu = nullptr;
    QMenu* m_helpMenu = nullptr;
    QAction* m_quitAction = nullptr;
    QAction* m_flyAction = nullptr;
    QAction* m_orbitAction = nullptr;
    QAction* m_topDownAction = nullptr;
    QAction* m_englishAction = nullptr;
    QAction* m_persianAction = nullptr;
    QAction* m_aboutAction = nullptr;

    QToolBar* m_goToBar = nullptr;
    QLabel* m_latLabel = nullptr;
    QLabel* m_lonLabel = nullptr;
    QLabel* m_altLabel = nullptr;
    QDoubleSpinBox* m_latInput = nullptr;
    QDoubleSpinBox* m_lonInput = nullptr;
    QDoubleSpinBox* m_altInput = nullptr;
    QPushButton* m_goButton = nullptr;
};

} // namespace TerraGlide::Demo
