// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <atomic>
#include <functional>
#include <optional>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUrl>
#include <stdexcept>

namespace TerraGlide {

/// Work on a map stopped: no connection, a full disk, damaged data. The message is for the log and the user.
class MapError : public std::runtime_error
{
public:
    enum class Kind
    {
        Network,
        NoData, ///< the servers have nothing for this place
        Disk,
        Other,
    };
    explicit MapError(const QString& message, Kind kind = Kind::Other)
        : std::runtime_error(message.toStdString()), m_kind(kind)
    {
    }
    [[nodiscard]] Kind kind() const { return m_kind; }

private:
    Kind m_kind;
};

/// The user pressed Cancel.
class MapCancelled : public std::runtime_error
{
public:
    MapCancelled() : std::runtime_error("cancelled") {}
};

/// Blocking downloads for worker threads. Create and use it in the same thread. Everything is tried several
/// times, then MapError is thrown; MapCancelled when `cancelled` becomes true.
class Http
{
public:
    explicit Http(const std::atomic_bool& cancelled) : m_cancelled(cancelled) {}

    struct Range
    {
        QUrl url;
        quint64 offset = 0;
        quint64 length = 0; ///< 0: the whole file
    };

    [[nodiscard]] QByteArray get(const QUrl& url);
    /// `key`: sent as "Authorization: Bearer".
    [[nodiscard]] QByteArray post(const QUrl& url, const QByteArray& json, const QByteArray& key = {});
    /// Whether the address answers right now with "200 OK"; does not try again.
    [[nodiscard]] bool answers(const QUrl& url);
    /// Several downloads at once; `received` gets each result with its index, in any order.
    void getAll(const QList<Range>& ranges,
                const std::function<void(qsizetype index, const QByteArray& data)>& received);
    /// The size of a file, or nullopt when the server has no such file.
    [[nodiscard]] std::optional<quint64> size(const QUrl& url);
    /// Saves a file; continues a partial download that is already there.
    void download(const QUrl& url, const QString& file, quint64 expectedSize,
                  const std::function<void(quint64 done)>& progress);

    static QByteArray userAgent();

private:
    const std::atomic_bool& m_cancelled;
};

} // namespace TerraGlide
