// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "MainWindow.h"

#include "terraglide/ui/MapSimWidget.h"

#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QToolBar>

namespace TerraGlide::Demo {

MainWindow::MainWindow(LanguageManager& languages, QWidget* parent) : QMainWindow(parent), m_languages(languages)
{
    m_mapSim = new MapSimWidget(this);
    setCentralWidget(m_mapSim);
    createActions();
    createGoToBar();
    connect(m_mapSim, &MapSimWidget::stateChanged, this, &MainWindow::syncPositionFields);
    connect(&m_languages, &LanguageManager::languageChanged, this, [this](Language language) {
        (language == Language::Persian ? m_persianAction : m_englishAction)->setChecked(true);
    });
    resize(1280, 800);
    retranslate();
}

void MainWindow::createActions()
{
    m_fileMenu = menuBar()->addMenu(QString());
    m_quitAction = m_fileMenu->addAction(QString(), qApp, &QApplication::closeAllWindows);
    m_quitAction->setShortcut(QKeySequence::Quit);

    m_viewMenu = menuBar()->addMenu(QString());
    m_cameraMenu = m_viewMenu->addMenu(QString());
    auto* modes = new QActionGroup(this);
    const auto addMode = [&](CameraMode mode, const QKeySequence& key) {
        QAction* action = m_cameraMenu->addAction(QString(), this, [this, mode] { m_mapSim->setCameraMode(mode); });
        action->setCheckable(true);
        action->setShortcut(key);
        modes->addAction(action);
        return action;
    };
    m_flyAction = addMode(CameraMode::Fly, QKeySequence(Qt::Key_F1));
    m_orbitAction = addMode(CameraMode::Orbit, QKeySequence(Qt::Key_F2));
    m_topDownAction = addMode(CameraMode::TopDown, QKeySequence(Qt::Key_F3));
    m_flyAction->setChecked(true);

    // Language names are always shown in their own language, so they are never translated.
    m_languageMenu = menuBar()->addMenu(QString());
    auto* languageGroup = new QActionGroup(this);
    const auto addLanguage = [&](Language language) {
        QAction* action = m_languageMenu->addAction(LanguageManager::nativeName(language), this,
                                                    [this, language] { m_languages.setLanguage(language); });
        action->setCheckable(true);
        action->setChecked(m_languages.language() == language);
        languageGroup->addAction(action);
        return action;
    };
    m_englishAction = addLanguage(Language::English);
    m_persianAction = addLanguage(Language::Persian);

    m_helpMenu = menuBar()->addMenu(QString());
    m_aboutAction = m_helpMenu->addAction(QString(), this, &MainWindow::showAbout);
}

void MainWindow::createGoToBar()
{
    m_goToBar = addToolBar(QString());
    m_goToBar->setObjectName(QStringLiteral("goToBar"));
    m_goToBar->setMovable(false);

    const auto makeInput = [this](double min, double max, int decimals, double step) {
        auto* input = new QDoubleSpinBox(m_goToBar);
        input->setRange(min, max);
        input->setDecimals(decimals);
        input->setSingleStep(step);
        input->setMinimumWidth(110);
        return input;
    };
    m_latLabel = new QLabel(m_goToBar);
    m_latInput = makeInput(-90.0, 90.0, 5, 0.001);
    m_lonLabel = new QLabel(m_goToBar);
    m_lonInput = makeInput(-180.0, 180.0, 5, 0.001);
    m_altLabel = new QLabel(m_goToBar);
    m_altInput = makeInput(-500.0, 100000.0, 0, 100.0);
    m_goButton = new QPushButton(m_goToBar);
    m_goButton->setDefault(true);

    for (QWidget* widget : std::initializer_list<QWidget*>{m_latLabel, m_latInput, m_lonLabel, m_lonInput, m_altLabel,
                                                           m_altInput, m_goButton})
        m_goToBar->addWidget(widget);
    connect(m_goButton, &QPushButton::clicked, this, &MainWindow::goToEnteredPosition);
}

void MainWindow::goToEnteredPosition()
{
    const GeoPoint target{m_latInput->value(), m_lonInput->value(), m_altInput->value()};
    if (!m_mapSim->setPosition(target))
        showStatus(tr("Invalid position"));
}

void MainWindow::syncPositionFields(const SimulationState& state)
{
    const QSignalBlocker blockLat(m_latInput);
    const QSignalBlocker blockLon(m_lonInput);
    const QSignalBlocker blockAlt(m_altInput);
    m_latInput->setValue(state.position.latitudeDeg);
    m_lonInput->setValue(state.position.longitudeDeg);
    m_altInput->setValue(state.position.altitudeM);
    switch (state.mode) {
    case CameraMode::Fly: m_flyAction->setChecked(true); break;
    case CameraMode::Orbit: m_orbitAction->setChecked(true); break;
    case CameraMode::TopDown: m_topDownAction->setChecked(true); break;
    }
}

void MainWindow::showStatus(const QString& message)
{
    statusBar()->showMessage(message, 8000);
}

QString MainWindow::statusText() const
{
    return statusBar()->currentMessage();
}

bool MainWindow::openCatalog(const QString& catalogFile, const QString& dataRoot)
{
    QString error;
    const auto catalog = DataCatalog::load(catalogFile, QDir(dataRoot), &error);
    if (!catalog) {
        showStatus(tr("Cannot load the data catalog: %1").arg(error));
        return false;
    }
    m_mapSim->setCatalog(*catalog);
    if (!catalog->missingFiles().isEmpty())
        showStatus(tr("Data files not found under %1").arg(QDir::toNativeSeparators(dataRoot)));
    return true;
}

void MainWindow::showAbout()
{
    QString text = tr("<h3>TerraGlide %1</h3><p>Offline 3D and 2D map with a flight-navigation simulator.</p>"
                      "<p>Copyright © 2026 Mohsen Mazaheri. All rights reserved.</p>")
                       .arg(QStringLiteral(TG_VERSION));
    if (const auto& catalog = m_mapSim->catalog(); catalog && !catalog->attributions().isEmpty()) {
        text += QStringLiteral("<p><b>%1</b><br>%2</p>")
                    .arg(tr("Map data"), catalog->attributions().join(QStringLiteral("<br>")).toHtmlEscaped());
    }
    QMessageBox::about(this, tr("About TerraGlide"), text);
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QMainWindow::changeEvent(event);
}

void MainWindow::retranslate()
{
    setWindowTitle(tr("TerraGlide Demo"));
    m_fileMenu->setTitle(tr("&File"));
    m_quitAction->setText(tr("&Quit"));
    m_viewMenu->setTitle(tr("&View"));
    m_cameraMenu->setTitle(tr("&Camera mode"));
    m_flyAction->setText(MapSimWidget::cameraModeName(CameraMode::Fly));
    m_orbitAction->setText(MapSimWidget::cameraModeName(CameraMode::Orbit));
    m_topDownAction->setText(MapSimWidget::cameraModeName(CameraMode::TopDown));
    m_languageMenu->setTitle(tr("&Language"));
    m_helpMenu->setTitle(tr("&Help"));
    m_aboutAction->setText(tr("&About TerraGlide"));
    m_goToBar->setWindowTitle(tr("Go to position"));
    m_latLabel->setText(tr("Latitude"));
    m_lonLabel->setText(tr("Longitude"));
    m_altLabel->setText(tr("Altitude (m)"));
    m_goButton->setText(tr("Go"));
    const QLocale locale;
    for (QDoubleSpinBox* input : {m_latInput, m_lonInput, m_altInput})
        input->setLocale(locale);
}

} // namespace TerraGlide::Demo
