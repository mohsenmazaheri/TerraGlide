// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MainWindow.h"

#include "AddMapDialog.h"
#include "GoToDialog.h"
#include "ManageMapsDialog.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/KeyboardPilot.h"
#include "terraglide/ui/MapSimWidget.h"

#include <algorithm>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QIcon>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>

namespace TerraGlide::Demo {

namespace {
constexpr int StatusMs = 12000;
constexpr int TidyMs = 3000;
} // namespace

MainWindow::MainWindow(LanguageManager& languages, QWidget* parent)
    : QMainWindow(parent), m_languages(languages)
{
    m_mapSim = new MapSimWidget(this);
    m_controls = new FlightControlPanel(m_mapSim->controller(), m_mapSim);
    m_mapSim->setSidePanel(m_controls);
    setCentralWidget(m_mapSim);
    connect(m_controls, &FlightControlPanel::restartRequested, m_mapSim, &MapSimWidget::restart);
    new KeyboardPilot(this, m_mapSim->controller(), *m_controls);

    QIcon icon;
    for (const int size : {16, 32, 48, 256})
        icon.addFile(QStringLiteral(":/icons/app-%1.png").arg(size));
    setWindowIcon(icon);

    createActions();
    createToolBar();
    connect(m_mapSim, &MapSimWidget::stateChanged, this, &MainWindow::syncCamera);
    connect(&m_languages, &LanguageManager::languageChanged, this, [this](Language language) {
        for (QAction* action : m_languageActions->actions())
            action->setChecked(action->data().toInt() == static_cast<int>(language));
    });
    resize(1440, 860);
    retranslate();
}

MainWindow::~MainWindow()
{
    delete m_addDialog; // they use m_service
    delete m_manageDialog;
}

void MainWindow::createActions()
{
    m_flightMenu = menuBar()->addMenu(QString());
    m_goToAction = m_flightMenu->addAction(QString(), this, &MainWindow::goToPosition);
    m_goToAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
    m_searchAction = m_flightMenu->addAction(QString(), m_mapSim, &MapSimWidget::startSearch);
    m_searchAction->setShortcut(QKeySequence::Find);
    m_restartAction = m_flightMenu->addAction(QString(), m_mapSim, &MapSimWidget::restart);
    m_flightMenu->addSeparator();
    m_quitAction = m_flightMenu->addAction(QString(), qApp, &QApplication::closeAllWindows);
    m_quitAction->setShortcut(QKeySequence::Quit);

    m_mapsMenu = menuBar()->addMenu(QString());
    m_addMapAction = m_mapsMenu->addAction(QString(), this, &MainWindow::addMap);
    m_addMapAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    m_manageMapsAction = m_mapsMenu->addAction(QString(), this, &MainWindow::manageMaps);
    m_addMapAction->setEnabled(false);
    m_manageMapsAction->setEnabled(false);

    m_viewMenu = menuBar()->addMenu(QString());
    m_cameras = new QActionGroup(this);
    Qt::Key key = Qt::Key_F1;
    for (const CameraMode mode :
         {CameraMode::Fly, CameraMode::Pilot, CameraMode::Orbit, CameraMode::TopDown}) {
        QAction* action = m_viewMenu->addAction(QString(), this,
                                                [this, mode] { m_mapSim->controller().setCameraMode(mode); });
        action->setCheckable(true);
        action->setChecked(mode == CameraMode::Fly);
        action->setData(static_cast<int>(mode));
        action->setShortcut(QKeySequence(key));
        key = static_cast<Qt::Key>(key + 1);
        m_cameras->addAction(action);
    }

    // Language names are always shown in their own language, so everyone finds theirs.
    m_languageMenu = menuBar()->addMenu(QString());
    m_languageActions = new QActionGroup(this);
    for (const Language language : LanguageManager::all()) {
        QAction* action = m_languageMenu->addAction(LanguageManager::nativeName(language), this,
                                                    [this, language] { m_languages.setLanguage(language); });
        action->setCheckable(true);
        action->setChecked(m_languages.language() == language);
        action->setData(static_cast<int>(language));
        m_languageActions->addAction(action);
    }

    m_helpMenu = menuBar()->addMenu(QString());
    m_keysAction = m_helpMenu->addAction(QString(), this, [this] {
        QMessageBox box(QMessageBox::NoIcon, tr("Keyboard"),
                        tr("<table cellspacing='8'>"
                           "<tr><td><b>← →</b></td><td>Turn left and right</td></tr>"
                           "<tr><td><b>↑ ↓</b></td><td>Dive and climb</td></tr>"
                           "<tr><td><b>Page Up, W</b></td><td>Climb while held</td></tr>"
                           "<tr><td><b>Page Down, S</b></td><td>Descend while held</td></tr>"
                           "<tr><td><b>+ −</b></td><td>Faster and slower</td></tr>"
                           "<tr><td><b>Space</b></td><td>Pause and continue</td></tr>"
                           "<tr><td><b>Ctrl+F</b></td><td>Search for a place</td></tr>"
                           "<tr><td><b>Home</b></td><td>Back to the start</td></tr>"
                           "<tr><td><b>F1 to F4</b></td><td>Change the camera</td></tr></table>"),
                        QMessageBox::NoButton, this);
        box.addButton(tr("Close"), QMessageBox::AcceptRole);
        box.exec();
    });
    m_aboutAction = m_helpMenu->addAction(QString(), this, &MainWindow::showAbout);
}

void MainWindow::createToolBar()
{
    m_toolBar = addToolBar(QString());
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    setContextMenuPolicy(Qt::NoContextMenu); // the tool bar stays

    m_mapLabel = new QLabel(m_toolBar);
    m_mapLabel->setObjectName(QStringLiteral("caption"));
    m_mapBox = new QComboBox(m_toolBar);
    connect(m_mapBox, &QComboBox::activated, this,
            [this](int index) { showMap(m_mapBox->itemData(index).toString()); });
    m_cameraLabel = new QLabel(m_toolBar);
    m_cameraLabel->setObjectName(QStringLiteral("caption"));
    m_toolBar->addWidget(m_mapLabel);
    m_toolBar->addWidget(m_mapBox);
    m_toolBar->addAction(m_addMapAction);
    m_toolBar->addSeparator();
    m_toolBar->addWidget(m_cameraLabel);
    m_toolBar->addActions(m_cameras->actions());
    auto* spacer = new QWidget(m_toolBar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolBar->addWidget(spacer);
    m_toolBar->addActions(m_languageActions->actions());
}

void MainWindow::loadMaps(const QString& dataRoot, const QString& downloads)
{
    m_dataRoot = dataRoot;
    if (!downloads.isEmpty()) {
        m_service = std::make_unique<MapService>(downloads, MapService::defaultAiFolder());
        m_service->store().tidy();
    }
    m_addMapAction->setEnabled(m_service != nullptr);
    m_manageMapsAction->setEnabled(m_service != nullptr);
    readMaps();
}

void MainWindow::readMaps()
{
    m_maps.clear();
    m_mapIds.clear();
    for (const char* id : {"yerevan", "tehran"}) {
        const QString key = QLatin1String(id);
        QString error;
        if (const auto catalog =
                DataCatalog::load(QStringLiteral(":/catalogs/%1.json").arg(key), QDir(m_dataRoot), &error)) {
            // Tehran is not in the published program; it is there for those who built its files.
            if (key == QLatin1String("yerevan") || catalog->missingFiles().isEmpty()) {
                m_mapIds.append(key);
                m_maps.insert(key, *catalog);
            }
        } else {
            statusBar()->showMessage(tr("Cannot load the map: %1").arg(error), StatusMs);
        }
    }
    if (m_service) {
        for (const InstalledMap& map : m_service->store().maps()) {
            if (!m_maps.contains(map.id))
                m_mapIds.append(map.id);
            m_maps.insert(map.id, map.catalog);
        }
    }
    fillMapBox();
}

void MainWindow::fillMapBox()
{
    const QSignalBlocker blocker(m_mapBox);
    const QString current = m_mapBox->currentData().toString();
    m_mapBox->clear();
    for (const QString& id : std::as_const(m_mapIds))
        m_mapBox->addItem(m_maps[id].name(LanguageManager::code(m_languages.language())), id);
    m_mapBox->setCurrentIndex(std::max(0, static_cast<int>(m_mapIds.indexOf(current))));
}

AddMapDialog* MainWindow::addMap()
{
    if (!m_service)
        return nullptr;
    if (!m_addDialog) {
        m_addDialog = new AddMapDialog(*m_service, LanguageManager::code(m_languages.language()), this);
        m_addDialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_addDialog, &AddMapDialog::mapInstalled, this, [this](const QString& id) {
            readMaps();
            showMap(id);
            if (m_manageDialog)
                m_manageDialog->refresh();
        });
    }
    m_addDialog->show();
    m_addDialog->raise();
    m_addDialog->activateWindow();
    return m_addDialog;
}

ManageMapsDialog* MainWindow::manageMaps()
{
    if (!m_service)
        return nullptr;
    if (!m_manageDialog) {
        m_manageDialog =
            new ManageMapsDialog(*m_service, LanguageManager::code(m_languages.language()), this);
        m_manageDialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_manageDialog, &ManageMapsDialog::removeRequested, this, &MainWindow::removeMaps);
    }
    m_manageDialog->show();
    m_manageDialog->raise();
    m_manageDialog->activateWindow();
    return m_manageDialog;
}

void MainWindow::removeMaps(const QStringList& ids, bool ai)
{
    if (!m_service)
        return;
    if (ids.contains(currentMap())) {
        for (const QString& other : std::as_const(m_mapIds)) {
            if (!ids.contains(other)) {
                showMap(other);
                break;
            }
        }
    }
    bool complete = true;
    for (const QString& id : ids)
        complete = m_service->store().remove(id) && complete;
    if (ai)
        complete = m_service->removeAi() && complete;
    readMaps();
    if (!complete) // the 3D view may still be reading; what remains then goes at the next start
        QTimer::singleShot(TidyMs, this, [this] { m_service->store().tidy(); });
    if (m_manageDialog)
        m_manageDialog->refresh();
    statusBar()->showMessage(tr("Removed."), StatusMs);
}

QString MainWindow::currentMap() const
{
    return m_mapSim->catalog() ? m_mapBox->currentData().toString() : QString();
}

bool MainWindow::showMap(const QString& id)
{
    const auto map = m_maps.constFind(id);
    if (map == m_maps.constEnd())
        return false;
    m_mapBox->setCurrentIndex(static_cast<int>(m_mapIds.indexOf(id)));
    m_mapSim->setCatalog(*map);
    if (map->missingFiles().isEmpty())
        statusBar()->clearMessage();
    else
        statusBar()->showMessage(tr("Map files not found under %1").arg(QDir::toNativeSeparators(m_dataRoot)),
                                 StatusMs);
    emit mapChanged(id);
    return true;
}

QString MainWindow::statusText() const
{
    return statusBar()->currentMessage();
}

void MainWindow::goToPosition()
{
    if (!m_mapSim->catalog())
        return;
    GoToDialog dialog(m_mapSim->catalog()->bounds(), m_mapSim->state().position, this);
    if (dialog.exec() == QDialog::Accepted)
        m_mapSim->setPosition(dialog.position());
}

void MainWindow::syncCamera(const SimulationState& state)
{
    for (QAction* action : m_cameras->actions()) {
        if (action->data().toInt() == static_cast<int>(state.mode) && !action->isChecked())
            action->setChecked(true);
    }
}

void MainWindow::showAbout()
{
    QString text = tr("<h3>Paraglider Simulator %1</h3><p>Fly over Yerevan and the cities you add, without "
                      "an internet connection.</p>"
                      "<p>Copyright © 2026 Mohsen Mazaheri. All rights reserved.</p>")
                       .arg(QStringLiteral(TG_VERSION));
    QStringList sources;
    for (const QString& id : std::as_const(m_mapIds)) {
        for (const QString& source : m_maps[id].attributions()) {
            if (!sources.contains(source))
                sources.append(source);
        }
    }
    QStringList escaped;
    for (const QString& source : std::as_const(sources))
        escaped.append(source.toHtmlEscaped());
    text +=
        QStringLiteral("<p><b>%1</b><br>%2</p>").arg(tr("Map data"), escaped.join(QStringLiteral("<br>")));
    QMessageBox box(QMessageBox::NoIcon, tr("About Paraglider Simulator"), text, QMessageBox::NoButton, this);
    box.setIconPixmap(windowIcon().pixmap(72, 72));
    box.addButton(tr("Close"), QMessageBox::AcceptRole);
    box.exec();
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QMainWindow::changeEvent(event);
}

void MainWindow::retranslate()
{
    setWindowTitle(tr("Paraglider Simulator"));
    m_flightMenu->setTitle(tr("&Flight"));
    m_goToAction->setText(tr("&Go to a GPS position…"));
    m_searchAction->setText(tr("&Search for a place…"));
    m_restartAction->setText(tr("&Restart"));
    m_quitAction->setText(tr("&Quit"));
    m_mapsMenu->setTitle(tr("&Maps"));
    m_addMapAction->setText(tr("&Add a city or region…"));
    m_addMapAction->setIconText(tr("Add a map…")); // in the tool bar
    m_manageMapsAction->setText(tr("&Manage maps…"));
    m_viewMenu->setTitle(tr("&Camera"));
    for (QAction* action : m_cameras->actions())
        action->setText(MapSimWidget::cameraModeName(static_cast<CameraMode>(action->data().toInt())));
    m_languageMenu->setTitle(tr("&Language"));
    m_helpMenu->setTitle(tr("&Help"));
    m_keysAction->setText(tr("&Keyboard"));
    m_aboutAction->setText(tr("&About Paraglider Simulator"));
    m_toolBar->setWindowTitle(tr("Tool bar"));
    m_mapLabel->setText(tr("Map"));
    m_cameraLabel->setText(tr("Camera"));
    const QString code = LanguageManager::code(m_languages.language());
    for (int i = 0; i < m_mapBox->count(); ++i)
        m_mapBox->setItemText(i, m_maps[m_mapBox->itemData(i).toString()].name(code));
}

} // namespace TerraGlide::Demo
