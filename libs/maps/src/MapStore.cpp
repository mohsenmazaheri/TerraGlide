// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/maps/MapStore.h"

#include <algorithm>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>

namespace TerraGlide {

namespace {

const QString CatalogName = QStringLiteral("catalog.json");
const QString RemovedMark = QStringLiteral("removed");
const QString WorkSuffix = QStringLiteral(".part");
const QString LockName = QStringLiteral("work.lock");

/// Only names newId() can produce: remove() must never leave the folder of the maps.
bool isId(const QString& id)
{
    static const QRegularExpression pattern(QStringLiteral("\\A[a-z0-9]+(-[a-z0-9]+)*\\z"));
    return pattern.match(id).hasMatch();
}

/// Deletes a map but keeps its mark until everything else is gone, so that tidy() finds the rest.
bool removeMarked(const QString& path)
{
    bool complete = true;
    for (const QFileInfo& info :
         QDir(path).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
        if (info.fileName() == RemovedMark)
            continue;
        const bool gone = info.isDir() && !info.isSymLink()
                              ? QDir(info.absoluteFilePath()).removeRecursively()
                              : QFile::remove(info.absoluteFilePath());
        complete = complete && gone;
    }
    return complete && QDir(path).removeRecursively();
}

} // namespace

MapStore::MapStore(const QString& root) : m_root(QDir::cleanPath(QDir(root).absolutePath())) {}

QString MapStore::defaultRoot()
{
    const QString chosen = qEnvironmentVariable("TG_MAPS_DIR");
    return chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                                  QStringLiteral("/maps")
                            : chosen;
}

QString MapStore::folder(const QString& id) const
{
    return m_root + QLatin1Char('/') + id;
}

QString MapStore::workFolder(const QString& id) const
{
    return folder(id) + WorkSuffix;
}

QList<InstalledMap> MapStore::maps() const
{
    QList<InstalledMap> result;
    const QFileInfoList folders =
        QDir(m_root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    QList<QDateTime> ages;
    for (const QFileInfo& info : folders) {
        const QDir dir(info.absoluteFilePath());
        if (!isId(info.fileName()) || dir.exists(RemovedMark))
            continue;
        auto catalog = DataCatalog::load(dir.filePath(CatalogName), dir);
        if (!catalog || !catalog->missingFiles().isEmpty())
            continue;
        const QDateTime age = QFileInfo(dir.filePath(CatalogName)).lastModified();
        const auto at = std::upper_bound(ages.begin(), ages.end(), age) - ages.begin();
        ages.insert(at, age);
        result.insert(at, {info.fileName(), *catalog, sizeOf(dir.path())});
    }
    return result;
}

bool MapStore::remove(const QString& id)
{
    if (!isId(id) || !QFileInfo::exists(folder(id)) || QFileInfo(folder(id)).isSymLink())
        return false;
    QFile mark(folder(id) + QLatin1Char('/') + RemovedMark);
    if (mark.open(QIODevice::WriteOnly))
        mark.close();
    return removeMarked(folder(id));
}

void MapStore::tidy()
{
    for (const QFileInfo& info :
         QDir(m_root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        const QString path = info.absoluteFilePath();
        const QString name = info.fileName();
        if (isId(name)) {
            if (QFileInfo::exists(path + QLatin1Char('/') + RemovedMark))
                removeMarked(path);
        } else if (name.endsWith(WorkSuffix) && isId(name.chopped(WorkSuffix.size()))) {
            QLockFile lock(path + QLatin1Char('/') + LockName); // held while another window is downloading
            if (lock.tryLock(0)) {
                lock.unlock();
                QDir(path).removeRecursively();
            }
        }
    }
}

QString MapStore::newId(const QString& englishName) const
{
    QString base;
    for (const QChar letter : englishName.normalized(QString::NormalizationForm_D).toLower()) {
        if ((letter >= QLatin1Char('a') && letter <= QLatin1Char('z')) ||
            (letter >= QLatin1Char('0') && letter <= QLatin1Char('9')))
            base += letter;
        else if (!letter.isMark() && !base.isEmpty() && !base.endsWith(QLatin1Char('-')))
            base += QLatin1Char('-');
    }
    constexpr qsizetype Longest = 40;
    base.truncate(Longest);
    while (base.endsWith(QLatin1Char('-')))
        base.chop(1);
    // The maps in resources/catalogs have these ids; Windows reserves names such as "con".
    if (base.size() < 4 || base == QLatin1String("tehran") || base == QLatin1String("yerevan"))
        base = base.isEmpty() ? QStringLiteral("map") : QStringLiteral("map-") + base;
    QString id = base;
    for (int number = 2; QFileInfo::exists(folder(id)) || QFileInfo::exists(workFolder(id)); ++number)
        id = QStringLiteral("%1-%2").arg(base).arg(number);
    return id;
}

bool MapStore::finish(const QString& id)
{
    return isId(id) && QDir().rename(workFolder(id), folder(id));
}

qint64 MapStore::freeBytes() const
{
    QDir dir(m_root);
    while (!dir.exists() && !dir.isRoot())
        dir.setPath(QFileInfo(dir.path()).path());
    return QStorageInfo(dir).bytesAvailable();
}

qint64 MapStore::sizeOf(const QString& folder)
{
    qint64 bytes = 0;
    QDirIterator files(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext())
        bytes += files.nextFileInfo().size();
    return bytes;
}

} // namespace TerraGlide
