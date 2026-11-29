// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/i18n/LocalFormat.h"

#include <QGuiApplication>
#include <QSignalSpy>
#include <QTest>

using namespace TerraGlide;

class TestI18n : public QObject
{
    Q_OBJECT

private slots:
    void startsInEnglish()
    {
        LanguageManager languages;
        QCOMPARE(languages.language(), Language::English);
        QCOMPARE(QLocale().language(), QLocale::English);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
    }

    void switchesToPersianAndBack()
    {
        LanguageManager languages;
        QSignalSpy spy(&languages, &LanguageManager::languageChanged);

        QVERIFY(languages.setLanguage(Language::Persian));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(languages.language(), Language::Persian);
        QCOMPARE(QLocale().language(), QLocale::Persian);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::RightToLeft);
        QCOMPARE(LocalFormat::tr("N"), QStringLiteral("شمالی")); // the embedded .qm is loaded

        QVERIFY(languages.setLanguage(Language::English));
        QCOMPARE(spy.count(), 2);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
        QCOMPARE(LocalFormat::tr("N"), QStringLiteral("N"));
    }

    void ignoresTheSameLanguage()
    {
        LanguageManager languages;
        QSignalSpy spy(&languages, &LanguageManager::languageChanged);
        QVERIFY(languages.setLanguage(Language::English));
        QCOMPARE(spy.count(), 0);
    }

    void namesLanguages()
    {
        QCOMPARE(LanguageManager::nativeName(Language::Persian), QStringLiteral("فارسی"));
        QCOMPARE(LanguageManager::nativeName(Language::English), QStringLiteral("English"));
        QCOMPARE(LanguageManager::code(Language::Persian), QStringLiteral("fa"));
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("fa")), Language::Persian);
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("en")), Language::English);
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("de"), Language::Persian), Language::Persian);
        QCOMPARE(LanguageManager::fromCode(QString()), Language::English);
    }

    void formatsInEnglish()
    {
        const LocalFormat format{LanguageManager::localeFor(Language::English)};
        QCOMPARE(format.latitude(35.6997), QStringLiteral("35.6997° N"));
        QCOMPARE(format.latitude(-33.5), QStringLiteral("33.5000° S"));
        QCOMPARE(format.longitude(51.338), QStringLiteral("51.3380° E"));
        QCOMPARE(format.longitude(-70.25), QStringLiteral("70.2500° W"));
        QCOMPARE(format.altitude(2500.4), QStringLiteral("2,500 m"));
        QCOMPARE(format.speed(100.0), QStringLiteral("360 km/h"));
        QCOMPARE(format.heading(45.0), QStringLiteral("045°"));
        QCOMPARE(format.heading(-0.2), QStringLiteral("000°"));
        QCOMPARE(format.heading(359.7), QStringLiteral("000°"));
    }

    void formatsInPersian()
    {
        LanguageManager languages;
        QVERIFY(languages.setLanguage(Language::Persian));
        const LocalFormat format{LanguageManager::localeFor(Language::Persian)};
        QCOMPARE(format.latitude(35.6997), QStringLiteral("۳۵٫۶۹۹۷° شمالی"));
        QCOMPARE(format.longitude(51.338), QStringLiteral("۵۱٫۳۳۸۰° شرقی"));
        QCOMPARE(format.altitude(2500.0), QStringLiteral("۲٬۵۰۰ متر"));
        QCOMPARE(format.speed(100.0), QStringLiteral("۳۶۰ کیلومتر بر ساعت"));
        QCOMPARE(format.heading(45.0), QStringLiteral("۰۴۵°"));
        QVERIFY(languages.setLanguage(Language::English));
    }
};

QTEST_MAIN(TestI18n)
#include "tst_i18n.moc"
