// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QList>
#include <QLocale>
#include <QObject>
#include <QTranslator>

namespace TerraGlide {

enum class Language
{
    English,
    Armenian,
    Persian,
};

/// Switches the whole application between English, Armenian and Persian at runtime: installs the translator
/// (widgets then get QEvent::LanguageChange and retranslate themselves), sets the default QLocale
/// used for numbers, and mirrors the layout for right-to-left languages.
class LanguageManager : public QObject
{
    Q_OBJECT

public:
    explicit LanguageManager(QObject* parent = nullptr);
    ~LanguageManager() override;

    /// Returns false if the translation could not be loaded (the language is left unchanged).
    bool setLanguage(Language language);

    [[nodiscard]] Language language() const { return m_language; }
    [[nodiscard]] QLocale locale() const { return localeFor(m_language); }

    [[nodiscard]] static QList<Language> all(); ///< in the order a language menu shows them
    [[nodiscard]] static QLocale localeFor(Language language);
    [[nodiscard]] static QString nativeName(Language language); ///< "English", "Հայերեն", "فارسی": never translated
    [[nodiscard]] static QString code(Language language);       ///< "en", "hy", "fa" (settings, map label fields)
    [[nodiscard]] static Language fromCode(const QString& code, Language fallback = Language::English);

signals:
    void languageChanged(TerraGlide::Language language);

private:
    Language m_language = Language::English;
    QTranslator m_translator;
    bool m_installed = false;
};

} // namespace TerraGlide
