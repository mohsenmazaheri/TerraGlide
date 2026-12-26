// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/i18n/LanguageManager.h"
#include "terraglide/i18n/LocalFormat.h"

#include <QGuiApplication>
#include <QSignalSpy>
#include <QTest>
#include <QTranslator>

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

    void switchesToArmenian()
    {
        LanguageManager languages;
        QVERIFY(languages.setLanguage(Language::Armenian));
        QCOMPARE(QLocale().language(), QLocale::Armenian);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
        const LocalFormat format{QLocale()};
        QCOMPARE(format.speed(10.0), QStringLiteral("36 կմ/ժ"));
        QCOMPARE(format.verticalSpeed(-1.5), QStringLiteral("\u22121,5 մ/վ"));
        QVERIFY(languages.setLanguage(Language::Persian)); // straight from one translation to another
        QCOMPARE(LocalFormat::tr("N"), QStringLiteral("شمالی"));
        QVERIFY(languages.setLanguage(Language::English));
    }

    void translatesEverything_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("Armenian") << QStringLiteral(":/i18n/terraglide_hy.qm");
        QTest::newRow("Persian") << QStringLiteral(":/i18n/terraglide_fa.qm");
    }

    void translatesEverything()
    {
        QFETCH(QString, file);
        QTranslator translator;
        QVERIFY(translator.load(file));
        // One text of every module; a missing translation comes back empty.
        const std::pair<const char*, const char*> texts[] = {
            {"TerraGlide::Demo::MainWindow", "Paraglider Simulator"}, {"TerraGlide::Demo::GoToDialog", "Go"},
            {"TerraGlide::FlightControlPanel", "Joystick"},           {"TerraGlide::FlightHud", "Above ground"},
            {"TerraGlide::MapSimWidget", "Behind"},                   {"TerraGlide::VectorMapView", "%1 km"}};
        for (const auto& [context, text] : texts)
            QVERIFY2(!translator.translate(context, text).isEmpty(), text);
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
        QCOMPARE(LanguageManager::nativeName(Language::Armenian), QStringLiteral("Հայերեն"));
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("hy")), Language::Armenian);
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("en")), Language::English);
        QCOMPARE(LanguageManager::all().size(), 3);
        QCOMPARE(LanguageManager::fromCode(QStringLiteral("de"), Language::Persian), Language::Persian);
        QCOMPARE(LanguageManager::fromCode(QString()), Language::English);
    }

    void formatsInEnglish()
    {
        const LocalFormat format{LanguageManager::localeFor(Language::English)};
        QCOMPARE(format.latitude(35.6997), QStringLiteral("35.69970° N"));
        QCOMPARE(format.latitude(-33.5), QStringLiteral("33.50000° S"));
        QCOMPARE(format.longitude(51.338), QStringLiteral("51.33800° E"));
        QCOMPARE(format.longitude(-70.25), QStringLiteral("70.25000° W"));
        QCOMPARE(format.altitude(2500.4), QStringLiteral("2,500 m"));
        QCOMPARE(format.speed(100.0), QStringLiteral("360 km/h"));
        QCOMPARE(format.verticalSpeed(1.26), QStringLiteral("+1.3 m/s"));
        QCOMPARE(format.verticalSpeed(-0.02), QStringLiteral("0.0 m/s")); // never "-0.0"
        QCOMPARE(format.factor(5.0), QStringLiteral("×5"));
        QCOMPARE(format.heading(45.0), QStringLiteral("045°"));
        QCOMPARE(format.heading(-0.2), QStringLiteral("000°"));
        QCOMPARE(format.heading(359.7), QStringLiteral("000°"));
    }

    void formatsInPersian()
    {
        LanguageManager languages;
        QVERIFY(languages.setLanguage(Language::Persian));
        const LocalFormat format{LanguageManager::localeFor(Language::Persian)};
        QCOMPARE(format.latitude(35.6997), QStringLiteral("۳۵٫۶۹۹۷۰° شمالی"));
        QCOMPARE(format.longitude(51.338), QStringLiteral("۵۱٫۳۳۸۰۰° شرقی"));
        QCOMPARE(format.altitude(2500.0), QStringLiteral("۲٬۵۰۰ متر"));
        QCOMPARE(format.speed(100.0), QStringLiteral("۳۶۰ کیلومتر/ساعت"));
        QCOMPARE(format.heading(45.0), QStringLiteral("۰۴۵°"));
        QVERIFY(languages.setLanguage(Language::English));
    }
};

QTEST_MAIN(TestI18n)
#include "tst_i18n.moc"
