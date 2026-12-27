// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/maps/MapArea.h"
#include "terraglide/maps/MapBuilder.h"
#include "terraglide/maps/MapPlan.h"
#include "terraglide/maps/MapStore.h"

#include <atomic>
#include <functional>
#include <memory>
#include <QList>
#include <QObject>
#include <QString>

class QThread;

namespace TerraGlide {

/// Finds, downloads and installs maps without blocking the window. One job runs at a time; a new one cancels
/// the one before. Each job ends with exactly one of the signals placesFound, planned, installed, aiInstalled
/// or failed, or with none after cancel().
class MapService : public QObject
{
    Q_OBJECT

public:
    enum class Failure
    {
        Network,
        NoData, ///< there is no map for this place
        Disk,
        Other,
    };
    Q_ENUM(Failure)

    MapService(const QString& mapsFolder, const QString& aiFolder, QObject* parent = nullptr);
    ~MapService() override;
    /// TG_AI_DIR, or a folder in the user's profile.
    static QString defaultAiFolder();

    [[nodiscard]] MapStore& store() { return m_store; }
    [[nodiscard]] bool isBusy() const { return m_cancelled != nullptr; }

    /// Searches by name. With the AI helper installed, it is asked too when nothing was found or when the
    /// text reads like a description.
    void search(const QString& text, const QString& language);
    void plan(const MapArea& area, MapSize size);
    void install(const MapPlan& plan);
    void cancel();

    [[nodiscard]] static quint64 aiDownloadBytes();
    [[nodiscard]] static quint64 aiInstalledBytes();
    [[nodiscard]] bool hasAi() const;
    [[nodiscard]] qint64 aiBytes() const;
    void installAi();
    bool removeAi();

signals:
    /// `suggested`: the last places of the list come from the AI helper.
    void placesFound(const QList<TerraGlide::MapArea>& places, int suggested);
    void planned(const TerraGlide::MapPlan& plan);
    void installed(const QString& id);
    void aiInstalled();
    void progress(TerraGlide::BuildStep step, double done);
    void failed(TerraGlide::MapService::Failure failure, const QString& details);

private:
    using Flag = std::shared_ptr<std::atomic_bool>;
    void start(const std::function<void(const Flag&)>& job);
    void post(const Flag& cancelled, const std::function<void()>& action, bool last = true);

    MapStore m_store;
    QString m_aiFolder;
    Flag m_cancelled; ///< of the running job
    QList<QThread*> m_threads;
};

} // namespace TerraGlide
