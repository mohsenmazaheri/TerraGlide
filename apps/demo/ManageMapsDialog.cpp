// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "ManageMapsDialog.h"

#include "MapText.h"

#include <algorithm>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace TerraGlide::Demo {

namespace {
enum Role
{
    IdRole = Qt::UserRole, ///< empty for the AI helper
    BytesRole,
    NameRole,
};
} // namespace

ManageMapsDialog::ManageMapsDialog(MapService& service, const QString& language, QWidget* parent)
    : QDialog(parent), m_service(service), m_language(language)
{
    setWindowTitle(tr("Manage maps"));
    auto* hint = new QLabel(tr("Your downloaded maps. Tick what you want to remove from the disk; you can "
                               "download it again at any time. "
                               "Yerevan belongs to the program and stays."),
                            this);
    hint->setWordWrap(true);
    m_list = new QListWidget(this);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setMinimumHeight(200);
    m_free = new QLabel(this);
    m_free->setObjectName(QStringLiteral("caption"));
    m_summary = new QLabel(this);
    m_remove = new QPushButton(tr("Remove…"), this);
    m_remove->setObjectName(QStringLiteral("primary"));
    m_remove->setAutoDefault(false);
    auto* close = new QPushButton(tr("Close"), this);
    close->setAutoDefault(false);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_summary, 1);
    buttons->addWidget(m_remove);
    buttons->addWidget(close);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(12);
    layout->addWidget(hint);
    layout->addWidget(m_list, 1);
    layout->addWidget(m_free);
    layout->addLayout(buttons);
    resize(520, 420);

    connect(m_list, &QListWidget::itemChanged, this, &ManageMapsDialog::updateSelection);
    connect(m_remove, &QPushButton::clicked, this, &ManageMapsDialog::confirm);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    refresh();
}

void ManageMapsDialog::refresh()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    const auto add = [this](const QString& name, const QString& id, qint64 bytes) {
        auto* item =
            new QListWidgetItem(tr("%1 — %2").arg(name, sizeText(static_cast<quint64>(bytes))), m_list);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        item->setData(IdRole, id);
        item->setData(BytesRole, bytes);
        item->setData(NameRole, name);
    };
    for (const InstalledMap& map : m_service.store().maps())
        add(map.catalog.name(m_language), map.id, map.bytes);
    if (const qint64 bytes = m_service.aiBytes(); bytes > 0) // also a download that was stopped halfway
        add(tr("AI helper for the search"), QString(), bytes);
    if (m_list->count() == 0) {
        auto* item = new QListWidgetItem(tr("You have not downloaded any maps yet."), m_list);
        item->setFlags(Qt::NoItemFlags);
    }
    m_free->setText(
        tr("Free on the disk: %1")
            .arg(sizeText(static_cast<quint64>(std::max<qint64>(0, m_service.store().freeBytes())))));
    updateSelection();
}

void ManageMapsDialog::updateSelection()
{
    qint64 bytes = 0;
    int count = 0;
    for (int row = 0; row < m_list->count(); ++row) {
        const QListWidgetItem* item = m_list->item(row);
        if (item->checkState() == Qt::Checked) {
            bytes += item->data(BytesRole).toLongLong();
            ++count;
        }
    }
    m_remove->setEnabled(count > 0);
    m_summary->setText(count > 0 ? tr("This frees %1.").arg(sizeText(static_cast<quint64>(bytes)))
                                 : QString());
}

void ManageMapsDialog::confirm()
{
    QStringList ids;
    QStringList names;
    bool ai = false;
    for (int row = 0; row < m_list->count(); ++row) {
        const QListWidgetItem* item = m_list->item(row);
        if (item->checkState() != Qt::Checked)
            continue;
        names.append(item->data(NameRole).toString());
        const QString id = item->data(IdRole).toString();
        ai = ai || id.isEmpty();
        if (!id.isEmpty())
            ids.append(id);
    }
    if (names.isEmpty())
        return;
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("Remove from the disk?"), QString(),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setText(tr("These will be deleted from this computer:") + QStringLiteral("\n\n• ") +
                 names.join(QStringLiteral("\n• ")) + QStringLiteral("\n\n") +
                 tr("To use them again you have to download them again."));
    auto* remove = box->addButton(tr("Remove"), QMessageBox::AcceptRole);
    makePrimary(remove);
    auto* keep = box->addButton(tr("Cancel"), QMessageBox::RejectRole);
    box->setDefaultButton(keep);
    connect(remove, &QPushButton::clicked, this, [this, ids, ai] { emit removeRequested(ids, ai); });
    box->open();
}

} // namespace TerraGlide::Demo
