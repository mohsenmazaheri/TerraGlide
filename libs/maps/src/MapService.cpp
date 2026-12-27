// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/maps/MapService.h"

#include "AiHelper.h"
#include "Http.h"
#include "PlaceSearch.h"

#include <algorithm>
#include <cmath>
#include <QNetworkProxyFactory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThread>
#include <utility>

namespace TerraGlide {

namespace {

constexpr int MostPlaces = 8;
constexpr int WordsOfADescription = 3;

MapService::Failure failureOf(MapError::Kind kind)
{
    switch (kind) {
    case MapError::Kind::Network:
        return MapService::Failure::Network;
    case MapError::Kind::NoData:
        return MapService::Failure::NoData;
    case MapError::Kind::Disk:
        return MapService::Failure::Disk;
    case MapError::Kind::Other:
        break;
    }
    return MapService::Failure::Other;
}

bool isSamePlace(const MapArea& a, const MapArea& b)
{
    constexpr double NearDeg = 0.05;
    return std::abs(a.center.latitudeDeg - b.center.latitudeDeg) < NearDeg &&
           std::abs(a.center.longitudeDeg - b.center.longitudeDeg) < NearDeg;
}

} // namespace

MapService::MapService(const QString& mapsFolder, const QString& aiFolder, QObject* parent)
    : QObject(parent), m_store(mapsFolder), m_aiFolder(aiFolder)
{
    QNetworkProxyFactory::setUseSystemConfiguration(true);
}

MapService::~MapService()
{
    cancel();
    for (QThread* thread : std::as_const(m_threads))
        thread->wait();
}

QString MapService::defaultAiFolder()
{
    const QString chosen = qEnvironmentVariable("TG_AI_DIR");
    return chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                                  QStringLiteral("/ai")
                            : chosen;
}

void MapService::start(const std::function<void(const Flag&)>& job)
{
    cancel();
    m_cancelled = std::make_shared<std::atomic_bool>(false);
    QThread* thread = QThread::create([this, job, flag = m_cancelled] {
        Failure failure = Failure::Other;
        QString details;
        try {
            job(flag);
            return;
        } catch (const MapCancelled&) {
            return;
        } catch (const MapError& error) {
            failure = failureOf(error.kind());
            details = QString::fromUtf8(error.what());
        } catch (const std::exception& error) {
            details = QString::fromUtf8(error.what());
        }
        post(flag, [this, failure, details] { emit failed(failure, details); });
    });
    thread->setParent(this);
    connect(thread, &QThread::finished, this, [this, thread] {
        m_threads.removeAll(thread);
        thread->deleteLater();
    });
    m_threads.append(thread);
    thread->start();
}

/// Runs `action` in the thread of the window, unless the job was cancelled in the meantime.
void MapService::post(const Flag& cancelled, const std::function<void()>& action, bool last)
{
    QMetaObject::invokeMethod(
        this,
        [this, cancelled, action, last] {
            if (cancelled != m_cancelled)
                return;
            if (last)
                m_cancelled.reset();
            action();
        },
        Qt::QueuedConnection);
}

void MapService::cancel()
{
    if (m_cancelled)
        *m_cancelled = true;
    m_cancelled.reset();
}

void MapService::search(const QString& text, const QString& language)
{
    start([this, text, language, ai = AiHelper(m_aiFolder)](const Flag& cancelled) {
        Http http(*cancelled);
        QList<MapArea> places = findPlaces(http, text, language, MostPlaces);
        static const QRegularExpression spaces(QStringLiteral("\\s+"));
        const bool description = text.split(spaces, Qt::SkipEmptyParts).size() >= WordsOfADescription;
        int suggested = 0;
        if ((places.isEmpty() || description) && ai.isInstalled()) {
            const QStringList names = ai.placesFor(http, text, [&cancelled] { return cancelled->load(); });
            for (const QString& name : names) {
                const QList<MapArea> found = findPlaces(http, name, language, 1);
                if (found.isEmpty() || std::any_of(places.cbegin(), places.cend(), [&](const MapArea& p) {
                        return isSamePlace(p, found[0]);
                    }))
                    continue;
                places.append(found[0]);
                ++suggested;
            }
        }
        post(cancelled, [this, places, suggested] { emit placesFound(places, suggested); });
    });
}

void MapService::plan(const MapArea& area, MapSize size)
{
    start([this, area, size, cache = m_store.root()](const Flag& cancelled) {
        const MapPlan plan = planMap(area, size, cache, *cancelled);
        post(cancelled, [this, plan] { emit planned(plan); });
    });
}

void MapService::install(const MapPlan& plan)
{
    start([this, plan, store = m_store](const Flag& cancelled) mutable {
        double shown = -1.0;
        const auto report = [&](BuildStep step, double done) {
            if (std::abs(done - shown) < 0.002)
                return;
            shown = done;
            post(cancelled, [this, step, done] { emit progress(step, done); }, false);
        };
        const QString id = buildMap(plan, store, report, *cancelled);
        post(cancelled, [this, id] { emit installed(id); });
    });
}

quint64 MapService::aiDownloadBytes()
{
    return AiHelper::downloadBytes();
}

quint64 MapService::aiInstalledBytes()
{
    return AiHelper::installedBytes();
}

bool MapService::hasAi() const
{
    return AiHelper(m_aiFolder).isInstalled();
}

qint64 MapService::aiBytes() const
{
    return AiHelper(m_aiFolder).bytes();
}

bool MapService::removeAi()
{
    return AiHelper(m_aiFolder).remove();
}

void MapService::installAi()
{
    start([this, ai = AiHelper(m_aiFolder), folder = m_aiFolder](const Flag& cancelled) mutable {
        const qint64 free = MapStore(folder).freeBytes();
        const qint64 needed = static_cast<qint64>(AiHelper::installedBytes() + (100U << 20U)) - ai.bytes();
        if (free >= 0 && free < needed)
            throw MapError(QStringLiteral("not enough free disk space"), MapError::Kind::Disk);
        Http http(*cancelled);
        double shown = -1.0;
        ai.install(http, [&](double done) {
            if (done - shown < 0.002)
                return;
            shown = done;
            post(cancelled, [this, done] { emit progress(BuildStep::Basemap, done); }, false);
        });
        post(cancelled, [this] { emit aiInstalled(); });
    });
}

} // namespace TerraGlide
