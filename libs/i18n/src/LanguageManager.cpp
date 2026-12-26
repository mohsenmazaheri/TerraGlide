// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/i18n/LanguageManager.h"

#include <QCoreApplication>
#include <QGuiApplication>

namespace TerraGlide {

LanguageManager::LanguageManager(QObject* parent) : QObject(parent)
{
    QLocale::setDefault(localeFor(m_language));
}

LanguageManager::~LanguageManager()
{
    if (m_installed)
        QCoreApplication::removeTranslator(&m_translator);
}

bool LanguageManager::setLanguage(Language language)
{
    if (language == m_language)
        return true;

    if (m_installed) {
        QCoreApplication::removeTranslator(&m_translator);
        m_installed = false;
    }
    if (language != Language::English) { // the source strings are English
        if (!m_translator.load(QStringLiteral(":/i18n/terraglide_%1.qm").arg(code(language))))
            return false;
        QCoreApplication::installTranslator(&m_translator);
        m_installed = true;
    }

    m_language = language;
    const QLocale newLocale = localeFor(language);
    QLocale::setDefault(newLocale);
    if (qobject_cast<QGuiApplication*>(QCoreApplication::instance()))
        QGuiApplication::setLayoutDirection(newLocale.textDirection());
    emit languageChanged(language);
    return true;
}

QList<Language> LanguageManager::all()
{
    return {Language::English, Language::Armenian, Language::Persian};
}

QLocale LanguageManager::localeFor(Language language)
{
    switch (language) {
    case Language::Armenian: return QLocale(QLocale::Armenian, QLocale::Armenia);
    case Language::Persian: return QLocale(QLocale::Persian, QLocale::Iran);
    case Language::English: break;
    }
    return QLocale(QLocale::English, QLocale::UnitedStates);
}

QString LanguageManager::nativeName(Language language)
{
    switch (language) {
    case Language::Armenian: return QStringLiteral("Հայերեն");
    case Language::Persian: return QStringLiteral("فارسی");
    case Language::English: break;
    }
    return QStringLiteral("English");
}

QString LanguageManager::code(Language language)
{
    switch (language) {
    case Language::Armenian: return QStringLiteral("hy");
    case Language::Persian: return QStringLiteral("fa");
    case Language::English: break;
    }
    return QStringLiteral("en");
}

Language LanguageManager::fromCode(const QString& value, Language fallback)
{
    for (const Language language : all()) {
        if (code(language) == value)
            return language;
    }
    return fallback;
}

} // namespace TerraGlide
