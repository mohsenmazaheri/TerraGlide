// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "DownloadDialog.h"

#include "MapText.h"

#include <algorithm>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>

namespace TerraGlide::Demo {

DownloadDialog::DownloadDialog(const MapPlan& plan, qint64 freeBytes, QWidget* parent)
    : QDialog(parent), m_plan(plan), m_freeBytes(freeBytes)
{
    setWindowTitle(tr("Download this map?"));
    m_plan.withBuildings = m_plan.buildingsBytes > 0;

    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(22, 20, 22, 18);
    grid->setHorizontalSpacing(36);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(0, 1);
    int row = 0;
    const auto line = [this, grid, &row](QWidget* name, QLabel* value) {
        grid->addWidget(name, row, 0);
        grid->addWidget(value, row++, 1, Qt::AlignRight | Qt::AlignVCenter);
    };
    const auto size = [this](quint64 bytes, bool exact) {
        return new QLabel(exact ? sizeText(bytes) : tr("about %1").arg(sizeText(bytes)), this);
    };

    auto* title = new QLabel(QStringLiteral("<span style='font-size:18px; font-weight:bold'>%1</span>")
                                 .arg(m_plan.area.name.toHtmlEscaped()),
                             this);
    grid->addWidget(title, row++, 0, 1, 2);
    auto* where = new QLabel(tr("%1 — %2 × %2 km around the centre")
                                 .arg(m_plan.area.region, QLocale().toString(sideKm(m_plan.size))),
                             this);
    where->setObjectName(QStringLiteral("caption"));
    where->setTextFormat(Qt::PlainText);
    where->setWordWrap(true);
    grid->addWidget(where, row++, 0, 1, 2);
    grid->setRowMinimumHeight(row++, 6);
    line(new QLabel(tr("2D map: streets, places, houses"), this), size(m_plan.basemapBytes, true));
    line(new QLabel(tr("Satellite images"), this), size(m_plan.imageryBytes, false));
    line(new QLabel(tr("Mountains and valleys (3D)"), this), size(m_plan.elevationBytes, false));
    if (m_plan.buildingsBytes > 0) {
        m_buildings = new QCheckBox(tr("More 3D buildings (Microsoft)"), this);
        m_buildings->setChecked(true);
        connect(m_buildings, &QCheckBox::toggled, this, [this](bool on) {
            m_plan.withBuildings = on;
            showTotals();
        });
        line(m_buildings, size(m_plan.buildingsBytes, true));
    }
    auto* rule = new QFrame(this);
    rule->setFrameShape(QFrame::HLine);
    grid->addWidget(rule, row++, 0, 1, 2);
    m_total = new QLabel(this);
    m_total->setObjectName(QStringLiteral("value"));
    auto* totalName = new QLabel(tr("Download"), this);
    totalName->setObjectName(QStringLiteral("value"));
    line(totalName, m_total);
    m_disk = new QLabel(this);
    line(new QLabel(tr("Space on the disk afterwards"), this), m_disk);
    line(new QLabel(tr("Free on the disk now"), this),
         new QLabel(sizeText(static_cast<quint64>(std::max<qint64>(0, freeBytes))), this));

    auto* note = new QLabel(
        tr("Where the free maps know no houses, the program puts made-up ones along the real streets."),
        this);
    note->setObjectName(QStringLiteral("caption"));
    note->setWordWrap(true);
    grid->addWidget(note, row++, 0, 1, 2);
    m_warning = new QLabel(failureText(MapService::Failure::Disk), this);
    m_warning->setObjectName(QStringLiteral("warning"));
    m_warning->setWordWrap(true);
    grid->addWidget(m_warning, row++, 0, 1, 2);
    grid->setRowMinimumHeight(row++, 6);

    auto* buttons = new QDialogButtonBox(this);
    m_download = buttons->addButton(tr("Download"), QDialogButtonBox::AcceptRole);
    makePrimary(m_download);
    buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    grid->addWidget(buttons, row, 0, 1, 2);
    setMinimumWidth(440);
    showTotals();
}

void DownloadDialog::showTotals()
{
    m_total->setText(tr("about %1").arg(sizeText(m_plan.downloadBytes())));
    m_disk->setText(tr("about %1").arg(sizeText(m_plan.installedBytes())));
    const bool fits = m_freeBytes < 0 || static_cast<quint64>(m_freeBytes) >= m_plan.workBytes();
    m_warning->setVisible(!fits);
    m_download->setEnabled(fits);
}

} // namespace TerraGlide::Demo
