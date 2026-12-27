// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "Http.h"

#include <algorithm>
#include <memory>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QThread>
#include <QTimer>
#include <vector>

namespace TerraGlide {

namespace {

constexpr int Attempts = 4;
constexpr int ParallelDownloads = 6;
constexpr int StalledMs = 30000;
constexpr int NotFound = 404;
constexpr int PartialContent = 206;
constexpr int RangeNotSatisfiable = 416;

QNetworkRequest requestFor(const QUrl& url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(Http::userAgent()));
    request.setTransferTimeout(StalledMs);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

/// Goes through the proxy of the system, but never for this computer itself (the AI helper).
class Network : public QNetworkAccessManager
{
public:
    explicit Network(const QUrl& url)
    {
        if (url.host() == QLatin1String("127.0.0.1"))
            setProxy(QNetworkProxy::NoProxy);
    }
};

int statusOf(const QNetworkReply& reply)
{
    return reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

void setRange(QNetworkRequest& request, quint64 offset, std::optional<quint64> last)
{
    request.setRawHeader("Range", "bytes=" + QByteArray::number(offset) + '-' +
                                      (last ? QByteArray::number(*last) : QByteArray()));
    request.setRawHeader("Accept-Encoding", "identity"); // offsets count bytes of the file itself
}

} // namespace

QByteArray Http::userAgent()
{
    return "ParagliderSimulator/" + QCoreApplication::applicationVersion().toLatin1() +
           " (+https://github.com/mohsenmazaheri/TerraGlide)";
}

void Http::getAll(const QList<Range>& ranges,
                  const std::function<void(qsizetype, const QByteArray&)>& received)
{
    Network network(ranges.isEmpty() ? QUrl() : ranges.constFirst().url);
    QEventLoop loop;
    std::vector<int> attempts(static_cast<size_t>(ranges.size()), 0);
    QList<qsizetype> waiting;
    for (qsizetype i = ranges.size() - 1; i >= 0; --i)
        waiting.append(i);
    int running = 0;
    QString failure;
    std::exception_ptr thrown;

    std::function<void()> startMore;
    const auto finish = [&](qsizetype index, QNetworkReply* reply) {
        reply->deleteLater();
        --running;
        const Range& range = ranges[index];
        const QByteArray data = reply->readAll();
        const bool complete = range.length == 0 || static_cast<quint64>(data.size()) == range.length;
        if (reply->error() == QNetworkReply::NoError && complete) {
            try {
                received(index, data);
            } catch (...) {
                thrown = std::current_exception();
            }
        } else if (++attempts[static_cast<size_t>(index)] < Attempts && statusOf(*reply) != NotFound) {
            waiting.append(index);
        } else {
            failure = QStringLiteral("%1: %2").arg(
                range.url.host(), complete ? reply->errorString() : QStringLiteral("incomplete answer"));
        }
        startMore();
    };
    startMore = [&] {
        while (failure.isEmpty() && !thrown && !m_cancelled && running < ParallelDownloads &&
               !waiting.isEmpty()) {
            const qsizetype index = waiting.takeLast();
            QNetworkRequest request = requestFor(ranges[index].url);
            if (ranges[index].length > 0)
                setRange(request, ranges[index].offset, ranges[index].offset + ranges[index].length - 1);
            QNetworkReply* reply = network.get(request);
            ++running;
            QObject::connect(reply, &QNetworkReply::finished, &loop,
                             [&finish, index, reply] { finish(index, reply); });
        }
        if (running == 0 || !failure.isEmpty() || thrown || m_cancelled)
            loop.quit();
    };
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, &loop, [&] {
        if (m_cancelled)
            loop.quit();
    });
    watch.start(100);
    QTimer::singleShot(0, &loop, startMore);
    if (!ranges.isEmpty())
        loop.exec();
    if (m_cancelled)
        throw MapCancelled();
    if (thrown)
        std::rethrow_exception(thrown);
    if (!failure.isEmpty())
        throw MapError(failure, MapError::Kind::Network);
}

QByteArray Http::get(const QUrl& url)
{
    QByteArray result;
    getAll({{url, 0, 0}}, [&result](qsizetype, const QByteArray& data) { result = data; });
    return result;
}

QByteArray Http::post(const QUrl& url, const QByteArray& json, const QByteArray& key)
{
    QString failure;
    for (int attempt = 0; attempt < Attempts; ++attempt) {
        Network network(url);
        QNetworkRequest request = requestFor(url);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        if (!key.isEmpty())
            request.setRawHeader("Authorization", "Bearer " + key);
        const std::unique_ptr<QNetworkReply> reply(network.post(request, json));
        QEventLoop loop;
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, reply.get(), [&] {
            if (m_cancelled)
                reply->abort();
        });
        watch.start(100);
        QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        if (!reply->isFinished())
            loop.exec();
        if (m_cancelled)
            throw MapCancelled();
        if (reply->error() == QNetworkReply::NoError)
            return reply->readAll();
        failure = QStringLiteral("%1: %2").arg(url.host(), reply->errorString());
    }
    throw MapError(failure, MapError::Kind::Network);
}

bool Http::answers(const QUrl& url)
{
    Network network(url);
    const std::unique_ptr<QNetworkReply> reply(network.get(requestFor(url)));
    QEventLoop loop;
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished())
        loop.exec();
    return reply->error() == QNetworkReply::NoError;
}

std::optional<quint64> Http::size(const QUrl& url)
{
    QString failure;
    for (int attempt = 0; attempt < Attempts; ++attempt) {
        Network network(url);
        const std::unique_ptr<QNetworkReply> reply(network.head(requestFor(url)));
        QEventLoop loop;
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, reply.get(), [&] {
            if (m_cancelled)
                reply->abort();
        });
        watch.start(100);
        QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        if (!reply->isFinished())
            loop.exec();
        if (m_cancelled)
            throw MapCancelled();
        if (statusOf(*reply) == NotFound)
            return std::nullopt;
        if (reply->error() == QNetworkReply::NoError)
            return reply->header(QNetworkRequest::ContentLengthHeader).toULongLong();
        failure = QStringLiteral("%1: %2").arg(url.host(), reply->errorString());
    }
    throw MapError(failure, MapError::Kind::Network);
}

void Http::download(const QUrl& url, const QString& file, quint64 expectedSize,
                    const std::function<void(quint64)>& progress)
{
    QFile output(file);
    if (!output.open(QIODevice::ReadWrite))
        throw MapError(QStringLiteral("%1: %2").arg(file, output.errorString()), MapError::Kind::Disk);
    QString failure;
    for (int attempt = 0; attempt < Attempts;) {
        auto done = static_cast<quint64>(output.size());
        if (expectedSize > 0 && done == expectedSize)
            return;
        if (expectedSize > 0 && done > expectedSize) { // not the same file
            output.resize(0);
            done = 0;
        }
        output.seek(static_cast<qint64>(done));
        Network network(url);
        QNetworkRequest request = requestFor(url);
        if (done > 0)
            setRange(request, done, std::nullopt);
        const std::unique_ptr<QNetworkReply> reply(network.get(request));
        const quint64 before = done;
        bool writable = true;
        bool started = false;
        const auto store = [&] {
            if (!writable || reply->bytesAvailable() == 0)
                return;
            const int status = statusOf(*reply);
            if (status != PartialContent && status != 200)
                return;
            if (!started && done > 0 &&
                status != PartialContent) { // the server ignored the range and starts again
                output.resize(0);
                output.seek(0);
                done = 0;
            }
            started = true;
            const QByteArray data = reply->readAll();
            writable = output.write(data) == data.size();
            done += static_cast<quint64>(data.size());
            progress(done);
            if (!writable)
                reply->abort();
        };
        QEventLoop loop;
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, reply.get(), [&] {
            if (m_cancelled)
                reply->abort();
        });
        watch.start(100);
        QObject::connect(reply.get(), &QNetworkReply::readyRead, &loop, store);
        QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        if (!reply->isFinished())
            loop.exec();
        if (m_cancelled)
            throw MapCancelled();
        store();
        if (!writable || !output.flush())
            throw MapError(QStringLiteral("%1: %2").arg(file, output.errorString()), MapError::Kind::Disk);
        if (reply->error() == QNetworkReply::NoError && (expectedSize == 0 || done == expectedSize))
            return;
        if (statusOf(*reply) == RangeNotSatisfiable)
            output.resize(0);
        failure = QStringLiteral("%1: %2").arg(url.host(), reply->error() == QNetworkReply::NoError
                                                               ? QStringLiteral("wrong file size")
                                                               : reply->errorString());
        attempt =
            done > before ? 0 : attempt + 1; // a slow connection may break often, as long as it moves on
        QThread::msleep(500);
    }
    throw MapError(failure, MapError::Kind::Network);
}

} // namespace TerraGlide
