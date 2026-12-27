// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "AddMapDialog.h"

#include "DownloadDialog.h"
#include "MapText.h"

#include <cmath>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace TerraGlide::Demo {

AddMapDialog::AddMapDialog(MapService& service, const QString& language, QWidget* parent)
    : QDialog(parent), m_service(service), m_language(language)
{
    setWindowTitle(tr("Add a city or region"));

    auto* hint =
        new QLabel(tr("Type the name of a city or region anywhere in the world, in any language."), this);
    hint->setWordWrap(true);
    m_text = new QLineEdit(this);
    m_text->setPlaceholderText(tr("For example Isfahan, or “the city with the Eiffel Tower”"));
    m_text->setMaxLength(200);
    m_search = new QPushButton(tr("Search"), this);
    m_search->setAutoDefault(false);
    m_list = new QListWidget(this);
    m_list->setMinimumHeight(210);
    m_list->setWordWrap(true);
    m_sizeLabel = new QLabel(tr("Size of the map"), this);
    m_size = new QComboBox(this);
    for (const auto& [size, name] : {std::pair{MapSize::Small, tr("Small, %1 × %1 km")},
                                     std::pair{MapSize::Medium, tr("Medium, %1 × %1 km")},
                                     std::pair{MapSize::Large, tr("Large, %1 × %1 km")}})
        m_size->addItem(name.arg(QLocale().toString(sideKm(size))), static_cast<int>(size));
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setMinimumHeight(36);
    m_progress = new QProgressBar(this);
    m_progress->setTextVisible(false);
    m_ai = new QPushButton(tr("Get the AI helper…"), this);
    m_ai->setAutoDefault(false);
    m_next = new QPushButton(tr("Show the download size"), this);
    m_next->setObjectName(QStringLiteral("primary"));
    m_next->setAutoDefault(false);
    m_close = new QPushButton(this);
    m_close->setAutoDefault(false);

    auto* searchRow = new QHBoxLayout;
    searchRow->addWidget(m_text, 1);
    searchRow->addWidget(m_search);
    auto* sizeRow = new QHBoxLayout;
    sizeRow->addWidget(m_sizeLabel);
    sizeRow->addWidget(m_size, 1);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_ai);
    buttons->addStretch(1);
    buttons->addWidget(m_next);
    buttons->addWidget(m_close);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(hint);
    layout->addLayout(searchRow);
    layout->addWidget(m_list, 1);
    layout->addLayout(sizeRow);
    layout->addWidget(m_status);
    layout->addWidget(m_progress);
    layout->addLayout(buttons);
    resize(580, 540);

    connect(m_text, &QLineEdit::returnPressed, this, &AddMapDialog::search);
    connect(m_text, &QLineEdit::textChanged, this, &AddMapDialog::updateButtons);
    connect(m_search, &QPushButton::clicked, this, &AddMapDialog::search);
    connect(m_list, &QListWidget::currentRowChanged, this, &AddMapDialog::placeChosen);
    connect(m_ai, &QPushButton::clicked, this, &AddMapDialog::askForAi);
    connect(m_close, &QPushButton::clicked, this, &AddMapDialog::reject);
    const auto plan = [this] {
        const int row = m_list->currentRow();
        if (m_task != Task::None || row < 0 || row >= m_places.size())
            return;
        setTask(Task::Plan);
        showStatus(tr("Asking for the size of the map…"));
        m_service.plan(m_places[row], static_cast<MapSize>(m_size->currentData().toInt()));
    };
    connect(m_next, &QPushButton::clicked, this, plan);
    connect(m_list, &QListWidget::itemDoubleClicked, this, plan);

    connect(&m_service, &MapService::placesFound, this, &AddMapDialog::showPlaces);
    connect(&m_service, &MapService::planned, this, &AddMapDialog::askForDownload);
    connect(&m_service, &MapService::progress, this, &AddMapDialog::showProgress);
    connect(&m_service, &MapService::installed, this, [this](const QString& id) {
        setTask(Task::None);
        emit mapInstalled(id);
        accept();
    });
    connect(&m_service, &MapService::aiInstalled, this, [this] {
        setTask(Task::None);
        showStatus(tr("The AI helper is ready."));
        if (!m_text->text().trimmed().isEmpty())
            search();
    });
    connect(&m_service, &MapService::failed, this,
            [this](MapService::Failure failure, const QString& details) {
                setTask(Task::None);
                showStatus(failureText(failure), true);
                m_status->setToolTip(details);
            });
    setTask(Task::None);
}

AddMapDialog::~AddMapDialog()
{
    if (m_task != Task::None)
        m_service.cancel();
}

void AddMapDialog::setSearchText(const QString& text)
{
    m_text->setText(text);
}

void AddMapDialog::reject()
{
    if (m_task == Task::None) {
        QDialog::reject();
        return;
    }
    m_service.cancel(); // the first press stops the work, the second one closes the window
    setTask(Task::None);
    showStatus(tr("Stopped."));
}

void AddMapDialog::setTask(Task task)
{
    m_task = task;
    const bool busy = task != Task::None;
    const bool loading = task == Task::Install || task == Task::InstallAi;
    m_progress->setVisible(busy);
    m_progress->setRange(0, loading ? 1000 : 0); // no range: only shows that something happens
    m_progress->setValue(0);
    m_close->setText(busy ? tr("Stop") : tr("Close"));
    for (QWidget* widget :
         {static_cast<QWidget*>(m_text), static_cast<QWidget*>(m_list), static_cast<QWidget*>(m_size)})
        widget->setEnabled(!busy);
    updateButtons();
}

void AddMapDialog::updateButtons()
{
    const bool busy = m_task != Task::None;
    m_search->setEnabled(!busy && !m_text->text().trimmed().isEmpty());
    m_next->setEnabled(!busy && m_list->currentRow() >= 0);
    m_ai->setVisible(!m_service.hasAi());
    m_ai->setEnabled(!busy);
}

void AddMapDialog::showStatus(const QString& text, bool warning)
{
    m_status->setText(text);
    m_status->setToolTip(QString());
    m_status->setObjectName(warning ? QStringLiteral("warning") : QStringLiteral("caption"));
    m_status->style()->unpolish(m_status); // reads the colour for the new name
    m_status->style()->polish(m_status);
}

void AddMapDialog::search()
{
    const QString text = m_text->text().trimmed();
    if (m_task != Task::None || text.isEmpty())
        return;
    m_list->clear();
    m_places.clear();
    setTask(Task::Search);
    showStatus(m_service.hasAi() ? tr("Searching, with the help of the AI if needed…") : tr("Searching…"));
    m_service.search(text, m_language);
}

void AddMapDialog::showPlaces(const QList<MapArea>& places, int suggested)
{
    m_list->clear();
    m_places = places;
    for (qsizetype i = 0; i < places.size(); ++i) {
        QString text = places[i].name + QLatin1Char('\n') + places[i].region;
        if (i >= places.size() - suggested)
            text += QStringLiteral(" — ") + tr("suggested by the AI");
        m_list->addItem(text);
    }
    setTask(Task::None);
    if (!places.isEmpty()) {
        m_list->setCurrentRow(0);
        m_list->setFocus();
        showStatus(suggested > 0 ? tr("The AI can be wrong. Check that it is the place you mean.")
                                 : tr("Choose a place."));
    } else if (m_service.hasAi()) {
        showStatus(tr("Nothing found. Try another name or spelling."), true);
    } else {
        showStatus(tr("Nothing found. Try another name or spelling, or get the free AI helper: it "
                      "understands descriptions too."),
                   true);
    }
    updateButtons();
}

void AddMapDialog::placeChosen()
{
    const int row = m_list->currentRow();
    if (row >= 0 && row < m_places.size())
        m_size->setCurrentIndex(m_size->findData(static_cast<int>(sizeFor(m_places[row]))));
    updateButtons();
}

void AddMapDialog::askForDownload(const MapPlan& plan)
{
    setTask(Task::None);
    showStatus({});
    auto* dialog = new DownloadDialog(plan, m_service.store().freeBytes(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        setTask(Task::Install);
        m_service.install(dialog->plan());
    });
    dialog->open();
}

void AddMapDialog::showProgress(BuildStep step, double done)
{
    m_progress->setValue(static_cast<int>(std::lround(done * m_progress->maximum())));
    const int percent = static_cast<int>(std::floor(done * 100.0));
    if (m_task == Task::InstallAi) {
        showStatus(tr("Downloading the AI helper: %1%").arg(QLocale().toString(percent)));
        return;
    }
    QString what;
    switch (step) {
    case BuildStep::Basemap:
        what = tr("2D map");
        break;
    case BuildStep::Elevation:
        what = tr("mountains and valleys");
        break;
    case BuildStep::Imagery:
        what = tr("satellite images");
        break;
    case BuildStep::Buildings:
        what = tr("3D buildings");
        break;
    }
    showStatus(tr("Downloading: %1 (%2%). You can go on flying.").arg(what).arg(QLocale().toString(percent)));
}

void AddMapDialog::askForAi()
{
    const qint64 free = m_service.store().freeBytes();
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("Free AI helper"),
                                tr("<p>The AI helper finds a place also from a description, such as “the "
                                   "city with the Eiffel Tower”. It runs on this "
                                   "computer, costs nothing and needs no account; only the names of places "
                                   "are looked up on the internet.</p>"
                                   "<p>Model: Qwen3.5 2B (Apache 2.0), with llama.cpp (MIT)</p>"
                                   "<p><b>Download: %1, once</b><br>Free on the disk now: %2</p>"
                                   "<p>You can remove it under “Manage maps”.</p>")
                                    .arg(sizeText(MapService::aiDownloadBytes()),
                                         sizeText(static_cast<quint64>(std::max<qint64>(0, free)))),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    auto* download = box->addButton(tr("Download"), QMessageBox::AcceptRole);
    makePrimary(download);
    box->addButton(tr("Cancel"), QMessageBox::RejectRole);
    connect(download, &QPushButton::clicked, this, [this] {
        setTask(Task::InstallAi);
        m_service.installAi();
    });
    box->open();
}

} // namespace TerraGlide::Demo
