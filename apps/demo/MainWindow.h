// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/sim/SimulationState.h"

#include <QHash>
#include <QList>
#include <QMainWindow>

class QAction;
class QActionGroup;
class QComboBox;
class QLabel;
class QMenu;
class QToolBar;

namespace TerraGlide {
class FlightControlPanel;
class MapSimWidget;
}

namespace TerraGlide::Demo {

/// The Paraglider Simulator window: MapSimWidget with the flight controls, a tool bar to choose the map,
/// the camera and the language, and menus with the rarer commands.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(LanguageManager& languages, QWidget* parent = nullptr);

    [[nodiscard]] MapSimWidget* mapSim() const { return m_mapSim; }
    [[nodiscard]] FlightControlPanel* controls() const { return m_controls; }
    [[nodiscard]] QString statusText() const;

    /// Reads the built-in map catalogs ("tehran", "yerevan"); their files are looked up under `dataRoot`.
    void loadMaps(const QString& dataRoot);
    [[nodiscard]] QStringList mapIds() const { return m_mapIds; }
    [[nodiscard]] QString currentMap() const;
    /// Shows a map; false for an unknown id. Missing files are reported in the status bar.
    bool showMap(const QString& id);

signals:
    void mapChanged(const QString& id);

protected:
    void changeEvent(QEvent* event) override;

private:
    void createActions();
    void createToolBar();
    void retranslate();
    void goToPosition();
    void showAbout();
    void syncCamera(const SimulationState& state);

    LanguageManager& m_languages;
    MapSimWidget* m_mapSim = nullptr;
    FlightControlPanel* m_controls = nullptr;
    QString m_dataRoot;
    QStringList m_mapIds;
    QHash<QString, DataCatalog> m_maps;

    QMenu* m_flightMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_languageMenu = nullptr;
    QMenu* m_helpMenu = nullptr;
    QAction* m_goToAction = nullptr;
    QAction* m_searchAction = nullptr;
    QAction* m_restartAction = nullptr;
    QAction* m_quitAction = nullptr;
    QAction* m_aboutAction = nullptr;
    QAction* m_keysAction = nullptr;
    QActionGroup* m_cameras = nullptr;
    QActionGroup* m_languageActions = nullptr;
    QToolBar* m_toolBar = nullptr;
    QLabel* m_mapLabel = nullptr;
    QLabel* m_cameraLabel = nullptr;
    QComboBox* m_mapBox = nullptr;
};

} // namespace TerraGlide::Demo
