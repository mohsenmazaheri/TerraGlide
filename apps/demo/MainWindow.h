// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/data/DataCatalog.h"
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/maps/MapService.h"
#include "terraglide/sim/SimulationState.h"

#include <memory>
#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QPointer>

class QAction;
class QActionGroup;
class QComboBox;
class QLabel;
class QMenu;
class QToolBar;

namespace TerraGlide {
class FlightControlPanel;
class MapSimWidget;
} // namespace TerraGlide

namespace TerraGlide::Demo {

class AddMapDialog;
class ManageMapsDialog;

/// The Paraglider Simulator window: MapSimWidget with the flight controls, a tool bar to choose the map,
/// the camera and the language, and menus with the rarer commands.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(LanguageManager& languages, QWidget* parent = nullptr);
    ~MainWindow() override;

    [[nodiscard]] MapSimWidget* mapSim() const { return m_mapSim; }
    [[nodiscard]] FlightControlPanel* controls() const { return m_controls; }
    [[nodiscard]] QString statusText() const;

    /// Reads the built-in map catalogs ("yerevan", and "tehran" if its files are there); their files are
    /// looked up under `dataRoot`. With a folder for downloads, its maps are listed too and the user can add
    /// and remove maps.
    void loadMaps(const QString& dataRoot, const QString& downloads = {});
    [[nodiscard]] QStringList mapIds() const { return m_mapIds; }
    [[nodiscard]] QString currentMap() const;
    /// Shows a map; false for an unknown id. Missing files are reported in the status bar.
    bool showMap(const QString& id);

    /// The window for adding a city; opens it when needed.
    AddMapDialog* addMap();
    ManageMapsDialog* manageMaps();
    /// Deletes downloaded maps. Leaves the open map first when it is one of them.
    void removeMaps(const QStringList& ids, bool ai);

signals:
    void mapChanged(const QString& id);

protected:
    void changeEvent(QEvent* event) override;

private:
    void createActions();
    void createToolBar();
    void retranslate();
    void readMaps();
    void fillMapBox();
    void goToPosition();
    void showAbout();
    void syncCamera(const SimulationState& state);

    LanguageManager& m_languages;
    MapSimWidget* m_mapSim = nullptr;
    FlightControlPanel* m_controls = nullptr;
    QString m_dataRoot;
    std::unique_ptr<MapService> m_service; ///< only with a folder for downloads
    QPointer<AddMapDialog> m_addDialog;
    QPointer<ManageMapsDialog> m_manageDialog;
    QStringList m_mapIds;
    QHash<QString, DataCatalog> m_maps;

    QMenu* m_flightMenu = nullptr;
    QMenu* m_mapsMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_languageMenu = nullptr;
    QMenu* m_helpMenu = nullptr;
    QAction* m_goToAction = nullptr;
    QAction* m_searchAction = nullptr;
    QAction* m_addMapAction = nullptr;
    QAction* m_manageMapsAction = nullptr;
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
