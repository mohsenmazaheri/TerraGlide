// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "AddMapDialog.h"
#include "DownloadDialog.h"
#include "MainWindow.h"
#include "ManageMapsDialog.h"
#include "terraglide/geocore/Geodesy.h"
#include "terraglide/map3d/IMapRenderer.h"
#include "terraglide/ui/FlightControlPanel.h"
#include "terraglide/ui/JoystickWidget.h"
#include "terraglide/ui/MapSimWidget.h"
#include "terraglide/ui/Theme.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>

using namespace TerraGlide;
using namespace TerraGlide::Demo;

namespace {

/// How many clearly different colours the 3D view shows: an empty view has a handful, terrain hundreds.
qsizetype colorsIn(QWidget* view)
{
    const QImage image = view->grab().toImage().scaled(96, 96).convertToFormat(QImage::Format_RGB32);
    QSet<QRgb> colors;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x)
            colors.insert(image.pixel(x, y) & 0xF8F8F8);
    }
    return colors.size();
}

/// Waits for the map. Single frames can be rich or empty while it loads and the camera moves, so ten in a row
/// count.
bool showsTheMap(QWidget* view)
{
    int inARow = 0;
    return QTest::qWaitFor([&] { return (inARow = colorsIn(view) > 250 ? inARow + 1 : 0) >= 10; }, 15000);
}

} // namespace

/// The whole program on a real screen with OpenGL and the downloaded maps. Skipped by CTest and CI (no
/// graphics card there); run it with: bash tools/dev.sh window-test
class TestWindow : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (QGuiApplication::platformName() == QLatin1String("offscreen"))
            QSKIP("needs a screen and OpenGL");
        Theme::apply(*qApp);
    }

    void fliesOverBothCities()
    {
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"));
        FlightController& flight = window.mapSim()->controller();
        QWidget* view = window.mapSim()->mapRenderer()->widget();
        window.show();
        flight.start();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        // Changing maps, languages and cameras while flying.
        for (const char* map : {"yerevan", "tehran", "yerevan"}) {
            QVERIFY(window.showMap(QLatin1String(map)));
            QVERIFY2(window.statusText().isEmpty(), qPrintable(window.statusText()));
            for (const Language language : LanguageManager::all())
                QVERIFY(languages.setLanguage(language));
            for (const CameraMode mode :
                 {CameraMode::Pilot, CameraMode::Orbit, CameraMode::TopDown, CameraMode::Fly}) {
                flight.setCameraMode(mode);
                QTest::qWait(150);
            }
            QVERIFY2(showsTheMap(view), map);
            const QImage frame = qobject_cast<QOpenGLWidget*>(view)->grabFramebuffer();
            int seeThrough = 0;
            for (int y = 0; y < frame.height(); y += 3) {
                for (int x = 0; x < frame.width(); x += 3)
                    seeThrough += qAlpha(frame.pixel(x, y)) < 255;
            }
            QCOMPARE(seeThrough, 0); // else the window shines through and bright ground gets coloured dots
            QVERIFY(flight.state().heightAboveGroundM && *flight.state().heightAboveGroundM > 100.0);
        }

        // A real mouse drag on the joystick turns the glider; letting go levels it out.
        JoystickWidget* stick = window.controls()->joystick();
        const QPoint middle = stick->rect().center();
        const double heading = flight.state().headingDeg;
        QTest::mousePress(stick, Qt::LeftButton, {}, middle);
        QTest::mouseMove(stick, middle + QPoint(50, 0));
        QTest::qWait(1500);
        QVERIFY(flight.state().rollDeg > 20.0);
        QTest::mouseRelease(stick, Qt::LeftButton, {}, middle + QPoint(50, 0));
        QVERIFY(flight.state().headingDeg != heading);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(flight.state().rollDeg) < 2.0, 5000);

        // The sliders change the speed of the glider and of time.
        window.controls()->speedSlider()->setValue(80);
        window.controls()->timeSlider()->setValue(20);
        const GeoPoint before = flight.state().position;
        QTest::qWait(1000);
        QVERIFY(flight.state().speedMps > 20.0);
        QVERIFY(Wgs84::chordDistanceM(before, flight.state().position) > 250.0);

        // The real button climbs, the slider goes low; the glider then flies over the roofs, not through
        // them.
        window.controls()->speedSlider()->setValue(40);
        window.controls()->timeSlider()->setValue(1);
        const IMapRenderer* map = window.mapSim()->mapRenderer();
        QVERIFY(window.mapSim()->setPosition({40.1853, 44.5151, 1350.0})); // the opera of Yerevan
        QTRY_VERIFY_WITH_TIMEOUT(map->roofHeight({40.1860, 44.5150, 0.0}), 15000);
        const double height = *flight.state().heightAboveGroundM;
        QTest::mousePress(window.controls()->climbButton(), Qt::LeftButton);
        QTest::qWait(2000);
        QTest::mouseRelease(window.controls()->climbButton(), Qt::LeftButton);
        QVERIFY(*flight.state().heightAboveGroundM > height + 5.0);
        window.controls()->heightSlider()->setValue(0);
        QTRY_VERIFY_WITH_TIMEOUT(*flight.state().heightAboveGroundM < 60.0, 20000);
        window.controls()->timeSlider()->setValue(4);
        int overRoofs = 0;
        double closest = 1000.0;
        const auto watch =
            connect(&flight, &FlightController::stateChanged, this, [&](const SimulationState& state) {
                if (const auto roof = map->roofHeight(state.position)) {
                    ++overRoofs;
                    closest = std::min(closest, state.position.altitudeM - *roof);
                }
            });
        QTest::qWait(8000);
        disconnect(watch);
        qInfo() << "over roofs:" << overRoofs << "closest:" << closest << "m";
        QVERIFY(overRoofs > 20);
        QVERIFY2(closest > 0.0, qPrintable(QString::number(closest)));
        if (const QString file = qEnvironmentVariable("TG_SAVE_WINDOW"); !file.isEmpty())
            QVERIFY(window.grab().save(file));

        window.resize(1000, 700);
        QVERIFY(showsTheMap(view));
    }

    /// Searching by typing, in every script; the field gives the keyboard back afterwards.
    void searchesForPlaces()
    {
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"));
        FlightController& flight = window.mapSim()->controller();
        QWidget* view = window.mapSim()->mapRenderer()->widget();
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        window.show();
        flight.start();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        struct Search
        {
            const char* map;
            Language language;
            QString typed;
            GeoPoint place;
        };
        for (const Search& search :
             {Search{"yerevan", Language::English, QStringLiteral("matenadaran"), {40.1920, 44.5211, 0.0}},
              Search{"yerevan", Language::Persian, QStringLiteral("کاسکاد"), {40.1915, 44.5156, 0.0}},
              Search{"tehran", Language::Persian, QStringLiteral("برج آزادی"), {35.6997, 51.3381, 0.0}},
              Search{"tehran", Language::Armenian, QStringLiteral("milad"), {35.7447, 51.3753, 0.0}}}) {
            if (window.currentMap() != QLatin1String(search.map))
                QVERIFY(window.showMap(QLatin1String(search.map)));
            QVERIFY(languages.setLanguage(search.language));
            window.mapSim()->startSearch();
            auto* field = window.findChild<QLineEdit*>(QStringLiteral("placeSearch"));
            QTRY_VERIFY(field->hasFocus());
            for (const QChar letter : search.typed) // keyClicks() only knows ASCII
                QTest::sendKeyEvent(QTest::Click, field, Qt::Key_unknown, QString(letter), Qt::NoModifier);
            auto* list = window.findChild<QListWidget*>(QStringLiteral("placeMatches"));
            QTRY_VERIFY_WITH_TIMEOUT(list->isVisible() && list->currentRow() == 0, 8000);
            QTest::keyClick(field, Qt::Key_Return);
            GeoPoint here = flight.state().position;
            here.altitudeM = 0.0;
            QVERIFY(Wgs84::chordDistanceM(here, search.place) < 1800.0);
            QVERIFY(!field->hasFocus());
            QVERIFY(showsTheMap(view));
        }
    }

    /// Adds a city from the internet as a user does, flies there and, with TG_REMOVE=1, removes it again:
    /// TG_ADD_MAP="Dilijan" TG_MAPS_DIR=<folder> bash tools/dev.sh window-test addsAndRemovesAMap
    /// TG_SAVE_DIALOGS=<folder> saves pictures of the windows, TG_LANGUAGE chooses their language.
    void addsAndRemovesAMap()
    {
        const QStringList wanted =
            qEnvironmentVariable("TG_ADD_MAP").split(QLatin1Char(';'), Qt::SkipEmptyParts);
        if (wanted.isEmpty() || !qEnvironmentVariableIsSet("TG_MAPS_DIR"))
            QSKIP("set TG_ADD_MAP to the name of a place and TG_MAPS_DIR to a folder");
        const QString pictures = qEnvironmentVariable("TG_SAVE_DIALOGS");
        const auto save = [&pictures](QWidget* widget, const char* name) {
            QTest::qWait(300);
            return pictures.isEmpty() ||
                   widget->grab().save(QStringLiteral("%1/%2.png").arg(pictures, QLatin1String(name)));
        };
        const auto primary = [](QWidget* dialog) {
            return dialog->findChild<QPushButton*>(QStringLiteral("primary"));
        };
        LanguageManager languages;
        languages.setLanguage(
            LanguageManager::fromCode(qEnvironmentVariable("TG_LANGUAGE", QStringLiteral("en"))));
        MainWindow window(languages);
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"), MapStore::defaultRoot());
        QWidget* view = window.mapSim()->mapRenderer()->widget();
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        window.show();
        window.mapSim()->controller().start();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        for (const QString& name : wanted) {
            const QStringList before = window.mapIds();
            QPointer<AddMapDialog> add = window.addMap();
            add->setSearchText(name);
            add->search();
            auto* next = primary(add);
            QTRY_VERIFY_WITH_TIMEOUT(next->isEnabled(), 60000);
            QVERIFY(save(add, "add-map"));
            next->click();
            QTRY_VERIFY_WITH_TIMEOUT(add->findChild<DownloadDialog*>(), 90000);
            auto* size = add->findChild<DownloadDialog*>();
            QVERIFY(save(size, "download-size"));
            QCOMPARE(window.mapIds(), before); // nothing is downloaded before the user agrees
            primary(size)->click();
            QTest::qWait(8000);
            if (add)
                QVERIFY(save(add, "downloading"));
            const auto stopped = [&add] { // the dialog waits for the user again: the download failed
                auto* again = add ? add->findChild<QPushButton*>(QStringLiteral("primary")) : nullptr;
                return again && again->isEnabled();
            };
            QTRY_VERIFY_WITH_TIMEOUT(window.mapIds().size() == before.size() + 1 || stopped(), 900000);
            if (stopped()) {
                for (const auto* label : add->findChildren<QLabel*>())
                    qWarning().noquote() << label->text() << label->toolTip();
                QFAIL("the map was not installed");
            }
            const QString id = window.mapIds().constLast();
            QCOMPARE(window.currentMap(), id); // flying there already
            QVERIFY2(window.statusText().isEmpty(), qPrintable(window.statusText()));
            QVERIFY(showsTheMap(view));
            QTest::qWait(6000);
            QVERIFY(window.mapSim()->state().heightAboveGroundM &&
                    *window.mapSim()->state().heightAboveGroundM > 50.0);
            QVERIFY(save(&window, "new-map"));
            qInfo() << "added" << id;
            if (!qEnvironmentVariableIsSet("TG_REMOVE"))
                continue;

            QPointer<ManageMapsDialog> manage = window.manageMaps();
            auto* list = manage->findChild<QListWidget*>();
            const QString shown = window.findChild<QComboBox*>()->currentText();
            for (int row = 0; row < list->count(); ++row) {
                if (list->item(row)->text().startsWith(shown + QStringLiteral(" — ")))
                    list->item(row)->setCheckState(Qt::Checked);
            }
            QVERIFY(primary(manage)->isEnabled());
            QVERIFY(save(manage, "manage-maps"));
            primary(manage)->click();
            QTRY_VERIFY(manage->findChild<QMessageBox*>());
            auto* question = manage->findChild<QMessageBox*>();
            QVERIFY(save(question, "remove"));
            primary(question)->click();
            QTRY_COMPARE(window.mapIds(), before);
            QVERIFY(window.currentMap() != id);
            QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(MapStore::defaultRoot() + QLatin1Char('/') + id),
                                     20000);
            QVERIFY(showsTheMap(view));
            manage->close();
        }
    }

    /// The pictures of the guides, in all languages; needs an added map of Gyumri: TG_PICTURES=docs/images
    /// bash tools/dev.sh window-test takesPictures
    void takesPictures()
    {
        const QString folder = qEnvironmentVariable("TG_PICTURES");
        if (folder.isEmpty())
            QSKIP("TG_PICTURES names no folder");
        LanguageManager languages;
        MainWindow window(languages);
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"), MapStore::defaultRoot());
        QVERIFY2(window.mapIds().contains(QStringLiteral("gyumri")),
                 "add Gyumri first: the pictures show it as an added city");
        QWidget* view = window.mapSim()->mapRenderer()->widget();
        window.showMaximized();
        window.mapSim()->controller().start();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto save = [&](const char* name, Language language) {
            QImageWriter writer(QStringLiteral("%1/%2-%3.jpg")
                                    .arg(folder, QLatin1String(name), LanguageManager::code(language)));
            writer.setQuality(86);
            writer.setOptimizedWrite(true);
            writer.setProgressiveScanWrite(true);
            return writer.write(window.grab().toImage().scaledToWidth(1600, Qt::SmoothTransformation));
        };
        auto* field = window.findChild<QLineEdit*>(QStringLiteral("placeSearch"));
        auto* list = window.findChild<QListWidget*>(QStringLiteral("placeMatches"));
        const auto type = [&](const QString& text) {
            window.mapSim()->startSearch();
            for (const QChar letter : text)
                QTest::sendKeyEvent(QTest::Click, field, Qt::Key_unknown, QString(letter), Qt::NoModifier);
            return QTest::qWaitFor([&] { return list->isVisible() && list->currentRow() == 0; }, 8000);
        };
        constexpr int AllStreetsMs = 14000; // the sharpest pictures of the ground come last

        for (const char* map : {"yerevan", "gyumri"}) {
            QVERIFY(window.showMap(QLatin1String(map)));
            QVERIFY(showsTheMap(view));
            QTest::qWait(AllStreetsMs);
            for (const Language language : LanguageManager::all()) {
                QVERIFY(languages.setLanguage(language));
                window.mapSim()->restart();
                QTest::qWait(2500);
                QVERIFY(save(map, language));
            }
        }

        // The size of a new map; asks the real servers but downloads nothing.
        QTemporaryDir downloads;
        window.loadMaps(QStringLiteral(TG_SOURCE_DIR "/data"), downloads.path());
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        for (const auto& [language, name] : {std::pair{Language::English, QStringLiteral("Isfahan")},
                                             std::pair{Language::Armenian, QStringLiteral("Գյումրի")},
                                             std::pair{Language::Persian, QStringLiteral("اصفهان")}}) {
            QVERIFY(languages.setLanguage(language));
            const QPointer<AddMapDialog> add = window.addMap();
            add->setSearchText(name);
            add->search();
            auto* next = add->findChild<QPushButton*>(QStringLiteral("primary"));
            QTRY_VERIFY_WITH_TIMEOUT(next->isEnabled(), 60000);
            next->click();
            QTRY_VERIFY_WITH_TIMEOUT(add->findChild<DownloadDialog*>(), 90000);
            auto* size = add->findChild<DownloadDialog*>();
            QTest::qWait(400);
            QImage picture(add->width() + size->width() + 60, std::max(add->height(), size->height()) + 40,
                           QImage::Format_RGB32);
            picture.fill(QColor(0x0C, 0x13, 0x1C));
            QPainter painter(&picture);
            const bool rightToLeft = language == Language::Persian;
            const int addX = rightToLeft ? size->width() + 40 : 20;
            const int sizeX = rightToLeft ? 20 : add->width() + 40;
            painter.drawPixmap(addX, 20, add->grab());
            painter.drawPixmap(sizeX, 20 + std::max(0, (add->height() - size->height()) / 2), size->grab());
            painter.end();
            QVERIFY(picture.save(
                QStringLiteral("%1/add-map-%2.jpg").arg(folder, LanguageManager::code(language)), "JPG", 90));
            size->reject();
            add->close();
            QTRY_VERIFY(!add);
        }

        // Republic Square has a name in every language of the program.
        QVERIFY(window.showMap(QStringLiteral("yerevan")));
        bool first = true;
        for (const auto& [language, name, begin] :
             {std::tuple{Language::English, QStringLiteral("Republic Square"), QStringLiteral("repub")},
              std::tuple{Language::Armenian, QStringLiteral("Հանրապետության հրապարակ"),
                         QStringLiteral("հանրապ")},
              std::tuple{Language::Persian, QStringLiteral("میدان جمهوری"), QStringLiteral("جمهوری")}}) {
            QVERIFY(languages.setLanguage(language));
            window.mapSim()->restart();
            QTest::qWait(300);
            QVERIFY(type(name));
            QTest::keyClick(field, Qt::Key_Return);
            QTest::qWait(first ? AllStreetsMs : 2500);
            window.mapSim()->restart(); // it flew on while the map was loading
            QVERIFY(type(name));
            QTest::keyClick(field, Qt::Key_Return);
            QTest::qWait(1500);
            QVERIFY(type(begin));
            QTest::qWait(1500);
            QVERIFY(save("search", language));
            QTest::keyClick(field, Qt::Key_Escape);
            first = false;
        }
    }
};

QTEST_MAIN(TestWindow)
#include "tst_window.moc"
