// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QHash>
#include <QString>

namespace TerraGlide {

/// The names of a map feature: the local name plus translations by language code.
struct LocalizedName
{
    QString local;                  ///< OpenStreetMap `name`, in the script of the country
    QHash<QString, QString> byCode; ///< "en", "fa", "hy"

    [[nodiscard]] bool isEmpty() const { return local.isEmpty() && byCode.isEmpty(); }

    /// The best name for readers of `languageCode`: the translation, else the local name when it is in
    /// that language's script, else English, else the local name.
    [[nodiscard]] QString text(const QString& languageCode) const;

    /// Reads `name`, `name:en`, `name:fa` and `name:hy` from feature tags.
    static LocalizedName fromTags(const QHash<QString, class QVariant>& tags);
};

/// Whether most letters of `text` belong to the script `languageCode` is written in.
[[nodiscard]] bool isInScriptOf(const QString& text, const QString& languageCode);

} // namespace TerraGlide
