// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/LabelText.h"

#include <QVariant>

namespace TerraGlide {

bool isInScriptOf(const QString& text, const QString& languageCode)
{
    QChar::Script wanted = QChar::Script_Latin;
    if (languageCode == QLatin1String("fa"))
        wanted = QChar::Script_Arabic;
    else if (languageCode == QLatin1String("hy"))
        wanted = QChar::Script_Armenian;

    int letters = 0;
    int matching = 0;
    for (const QChar c : text) {
        if (!c.isLetter())
            continue;
        ++letters;
        matching += c.script() == wanted;
    }
    return letters > 0 && matching * 2 > letters;
}

QString LocalizedName::text(const QString& languageCode) const
{
    if (const QString translated = byCode.value(languageCode); !translated.isEmpty())
        return translated;
    if (isInScriptOf(local, languageCode))
        return local;
    if (const QString english = byCode.value(QStringLiteral("en")); !english.isEmpty())
        return english;
    return local;
}

LocalizedName LocalizedName::fromTags(const QHash<QString, QVariant>& tags)
{
    LocalizedName name;
    name.local = tags.value(QStringLiteral("name")).toString();
    for (const char* code : {"en", "fa", "hy"}) {
        const QString value = tags.value(QStringLiteral("name:") + QLatin1String(code)).toString();
        if (!value.isEmpty())
            name.byCode.insert(QLatin1String(code), value);
    }
    return name;
}

} // namespace TerraGlide
