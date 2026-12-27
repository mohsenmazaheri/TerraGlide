// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <functional>
#include <QString>
#include <QStringList>

namespace TerraGlide {

class Http;

/// A small language model that runs on this computer (Qwen3.5 2B with llama.cpp). It turns a description such
/// as "the city with the Eiffel Tower" into the names of places. It is downloaded only when the user wants
/// it, and nothing the user types leaves the computer for it.
class AiHelper
{
public:
    explicit AiHelper(const QString& folder);

    [[nodiscard]] static quint64 downloadBytes();
    [[nodiscard]] static quint64 installedBytes(); ///< estimate
    [[nodiscard]] bool isInstalled() const;
    [[nodiscard]] qint64 bytes() const; ///< on the disk, also of an unfinished download

    /// Downloads the model and its program and checks both. Continues an interrupted download.
    void install(Http& http, const std::function<void(double done)>& progress);
    bool remove();

    /// Up to three places, best first, as "Paris, France". May be wrong: the user decides.
    [[nodiscard]] QStringList placesFor(Http& http, const QString& text,
                                        const std::function<bool()>& cancelled) const;

    /// Reads the model's answer; empty when it is not usable.
    static QStringList readAnswer(const QByteArray& json);

private:
    [[nodiscard]] QString program() const;
    [[nodiscard]] QString model() const;

    QString m_folder;
};

} // namespace TerraGlide
