// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "AiHelper.h"

#include "Http.h"
#include "terraglide/maps/MapStore.h"

#include <array>
#include <memory>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QUuid>

namespace TerraGlide {

namespace {

/// Fixed versions: exactly the files that were tested, checked by their SHA-256.
struct Download
{
    const char* url;
    const char* file;
    quint64 bytes;
    const char* sha256;
};
constexpr Download Model{"https://huggingface.co/unsloth/Qwen3.5-2B-GGUF/resolve/"
                         "f6d5376be1edb4d416d56da11e5397a961aca8ae/Qwen3.5-2B-Q4_K_M.gguf",
                         "Qwen3.5-2B-Q4_K_M.gguf", 1280835840,
                         "aaf42c8b7c3cab2bf3d69c355048d4a0ee9973d48f16c731c0520ee914699223"};
#ifdef Q_OS_WIN
constexpr Download Engine{
    "https://github.com/ggml-org/llama.cpp/releases/download/b13728/llama-b13728-bin-win-cpu-x64.zip",
    "llama-b13728-bin-win-cpu-x64.zip", 27792210,
    "3e924e1cdf2bbcd260e8e3083f9f16cffe32e405c8a1c4cbbb6e6231cf2df139"};
const QString ProgramName = QStringLiteral("llama-server.exe");
#else
constexpr Download Engine{
    "https://github.com/ggml-org/llama.cpp/releases/download/b13728/llama-b13728-bin-ubuntu-x64.tar.gz",
    "llama-b13728-bin-ubuntu-x64.tar.gz", 24831947,
    "c3522f56f9283d598c215741ce1e3ef1fc9f1e04ddd056a886d3e3daa7562e47"};
const QString ProgramName = QStringLiteral("llama-server");
#endif
constexpr quint64 UnpackedEngine = 75U << 20U;
constexpr int StartMs = 90000;
const QString ReadyMark = QStringLiteral("ready");

const char* const Task = "You find places on a map. The user names or describes a city or region in Persian, "
                         "Armenian, English or another language; words may "
                         "be misspelled. Answer with JSON. \"english\": the request translated into English. "
                         "\"places\": the real cities, towns or regions "
                         "that fit, best first, at most three, with their usual English names and countries. "
                         "If the user names one place, give only that one. "
                         "If the user names a landmark, give the city where it stands.";
constexpr std::array<std::pair<const char*, const char*>, 3> Examples{{
    {"شهر تخت جمشید",
     R"({"english": "the city of Persepolis", "places": [{"city": "Marvdasht", "country": "Iran"}, {"city": "Shiraz", "country": "Iran"}]})"},
    {"نقشه تبریز را می‌خواهم",
     R"({"english": "I want the map of Tabriz", "places": [{"city": "Tabriz", "country": "Iran"}]})"},
    {"Սևանա լճի մոտ քաղաք",
     R"({"english": "a town near Lake Sevan", "places": [{"city": "Sevan", "country": "Armenia"}, {"city": "Gavar", "country": "Armenia"}]})"},
}};
const char* const AnswerSchema = R"({"type": "object", "properties": {
    "english": {"type": "string", "maxLength": 160},
    "places": {"type": "array", "minItems": 1, "maxItems": 3, "items": {"type": "object", "properties": {
        "city": {"type": "string", "pattern": "^[A-Za-z][A-Za-z '.-]{1,50}$"},
        "country": {"type": "string", "pattern": "^[A-Za-z][A-Za-z '.-]{1,40}$"}}, "required": ["city", "country"]}}},
    "required": ["english", "places"]})";

QByteArray question(const QString& text)
{
    const auto message = [](const char* role, const QString& content) {
        return QJsonObject{{QStringLiteral("role"), QLatin1String(role)},
                           {QStringLiteral("content"), content}};
    };
    QJsonArray messages{message("system", QString::fromUtf8(Task))};
    for (const auto& [request, answer] : Examples) {
        messages.append(message("user", QString::fromUtf8(request)));
        messages.append(message("assistant", QString::fromUtf8(answer)));
    }
    constexpr qsizetype Longest = 300;
    messages.append(message("user", text.left(Longest)));
    const QJsonObject schema{{QStringLiteral("name"), QStringLiteral("places")},
                             {QStringLiteral("schema"), QJsonDocument::fromJson(AnswerSchema).object()}};
    return QJsonDocument(QJsonObject{{QStringLiteral("messages"), messages},
                                     {QStringLiteral("temperature"), 0},
                                     {QStringLiteral("max_tokens"), 200},
                                     {QStringLiteral("response_format"),
                                      QJsonObject{{QStringLiteral("type"), QStringLiteral("json_schema")},
                                                  {QStringLiteral("json_schema"), schema}}}})
        .toJson(QJsonDocument::Compact);
}

void check(const QString& path, const Download& download)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file) || hash.result().toHex() != download.sha256) {
        file.close();
        file.remove();
        throw MapError(QStringLiteral("%1 is damaged").arg(QLatin1String(download.file)),
                       MapError::Kind::Network);
    }
}

} // namespace

AiHelper::AiHelper(const QString& folder) : m_folder(QDir::cleanPath(folder)) {}

quint64 AiHelper::downloadBytes()
{
    return Model.bytes + Engine.bytes;
}

quint64 AiHelper::installedBytes()
{
    return Model.bytes + UnpackedEngine;
}

QString AiHelper::model() const
{
    return m_folder + QLatin1Char('/') + QLatin1String(Model.file);
}

QString AiHelper::program() const
{
    QDirIterator files(m_folder + QStringLiteral("/engine"), {ProgramName}, QDir::Files,
                       QDirIterator::Subdirectories);
    return files.hasNext() ? files.next() : QString();
}

bool AiHelper::isInstalled() const
{
    return QFileInfo::exists(m_folder + QLatin1Char('/') + ReadyMark) && !program().isEmpty() &&
           static_cast<quint64>(QFileInfo(model()).size()) == Model.bytes;
}

qint64 AiHelper::bytes() const
{
    return MapStore::sizeOf(m_folder);
}

bool AiHelper::remove()
{
    QFile::remove(m_folder + QLatin1Char('/') + ReadyMark);
    return QDir(m_folder).removeRecursively();
}

void AiHelper::install(Http& http, const std::function<void(double)>& progress)
{
    const QDir folder(m_folder);
    if (!folder.mkpath(QStringLiteral("engine")))
        throw MapError(QStringLiteral("cannot write to %1").arg(QDir::toNativeSeparators(m_folder)),
                       MapError::Kind::Disk);
    const auto total = static_cast<double>(downloadBytes());
    const QString archive = folder.filePath(QLatin1String(Engine.file));
    http.download(QUrl(QLatin1String(Engine.url)), archive, Engine.bytes,
                  [&](quint64 done) { progress(double(done) / total); });
    check(archive, Engine);
    http.download(QUrl(QLatin1String(Model.url)), model(), Model.bytes,
                  [&](quint64 done) { progress(double(Engine.bytes + done) / total); });
    check(model(), Model);

#ifdef Q_OS_WIN // part of Windows since 2018, also reads zip files
    const QString tar = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows")))
                            .filePath(QStringLiteral("System32/tar.exe"));
#else
    const QString tar = QStringLiteral("tar");
#endif
    QProcess unpack;
    unpack.start(tar, {QStringLiteral("-xf"), archive, QStringLiteral("-C"),
                       folder.filePath(QStringLiteral("engine"))});
    if (!unpack.waitForFinished(StartMs) || unpack.exitCode() != 0 || program().isEmpty())
        throw MapError(QStringLiteral("cannot unpack %1").arg(QLatin1String(Engine.file)),
                       MapError::Kind::Disk);
    QFile::remove(archive);
    QFile ready(folder.filePath(ReadyMark));
    if (!ready.open(QIODevice::WriteOnly))
        throw MapError(ready.errorString(), MapError::Kind::Disk);
}

QStringList AiHelper::readAnswer(const QByteArray& json)
{
    const QString content =
        QJsonDocument::fromJson(
            json)[QLatin1String("choices")][0][QLatin1String("message")][QLatin1String("content")]
            .toString();
    QStringList places;
    for (const QJsonValue& place :
         QJsonDocument::fromJson(content.toUtf8())[QLatin1String("places")].toArray()) {
        const QString city = place[QLatin1String("city")].toString().trimmed();
        const QString country = place[QLatin1String("country")].toString().trimmed();
        const QString name =
            city == country || country.isEmpty() ? city : city + QStringLiteral(", ") + country;
        if (!city.isEmpty() && !places.contains(name))
            places.append(name);
    }
    return places;
}

QStringList AiHelper::placesFor(Http& http, const QString& text, const std::function<bool()>& cancelled) const
{
    quint16 port = 0;
    {
        QTcpServer free; // the system chooses a free port
        if (!free.listen(QHostAddress::LocalHost))
            throw MapError(QStringLiteral("no free port for the AI helper"));
        port = free.serverPort();
    }
    // Only this program may ask: other programs on the computer do not know the key.
    const QByteArray key = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    QProcess server;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LLAMA_API_KEY"), QString::fromLatin1(key));
    server.setProcessEnvironment(environment);
    server.setStandardOutputFile(QProcess::nullDevice());
    server.setStandardErrorFile(QProcess::nullDevice());
    server.start(program(),
                 {QStringLiteral("--model"), model(), QStringLiteral("--host"), QStringLiteral("127.0.0.1"),
                  QStringLiteral("--port"), QString::number(port), QStringLiteral("--ctx-size"),
                  QStringLiteral("4096"), QStringLiteral("--parallel"), QStringLiteral("1"),
                  QStringLiteral("--no-ui"), QStringLiteral("--offline"), QStringLiteral("--reasoning"),
                  QStringLiteral("off")});
    const auto stop = [](QProcess* process) {
        process->kill();
        process->waitForFinished();
    };
    const std::unique_ptr<QProcess, decltype(stop)> stopAtTheEnd(&server, stop);
    if (!server.waitForStarted())
        throw MapError(QStringLiteral("the AI helper does not start: %1").arg(server.errorString()));

    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(port);
    QElapsedTimer clock;
    clock.start();
    for (;;) {
        if (cancelled())
            throw MapCancelled();
        if (server.waitForFinished(1) || server.state() == QProcess::NotRunning || clock.elapsed() > StartMs)
            throw MapError(QStringLiteral("the AI helper does not start"));
        if (http.answers(QUrl(base + QStringLiteral("/health"))))
            break;
        QThread::msleep(200);
    }
    return readAnswer(http.post(QUrl(base + QStringLiteral("/v1/chat/completions")), question(text), key));
}

} // namespace TerraGlide
