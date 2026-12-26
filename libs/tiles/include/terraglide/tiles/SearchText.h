// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QString>
#include <QStringList>

namespace TerraGlide {

/// Text as people type it, made comparable: lower case, no accents, one form of the Arabic and Persian
/// letters, Western digits, words separated by single spaces.
[[nodiscard]] QString searchText(const QString& text);

/// The sound of a word without its vowels, the same for Latin, Persian and Armenian letters:
/// "cascade", "کاسکاد" and "Կասկադ" all give "kskt". Lets people find a place in their own script although
/// the map only has its name in another one. Expects searchText().
[[nodiscard]] QString soundOf(const QString& word);

/// "azadi" for "azadi tower": without the words that only say what kind of place it is.
[[nodiscard]] QString withoutKindWords(const QString& searchText);

/// The sounds of all words except the kind words, joined by spaces.
[[nodiscard]] QString soundsOf(const QString& searchText);

} // namespace TerraGlide
