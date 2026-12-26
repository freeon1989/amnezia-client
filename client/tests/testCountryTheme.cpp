#include "country_theme/countryThemeCatalog.h"
#include "country_theme/countryThemeController.h"
#include "country_theme/countryThemeExitLookup.h"

#include <QDir>
#include <QImage>
#include <QImageReader>
#include <QSettings>
#include <QTemporaryDir>

#include <QtTest>

using namespace amnezia::country_theme;

namespace
{

    CountryThemeController::ReadValue reader(QSettings &settings)
    {
        return [&settings](const QString &key, const QVariant &fallback) { return settings.value(key, fallback); };
    }

    CountryThemeController::WriteValue writer(QSettings &settings)
    {
        return [&settings](const QString &key, const QVariant &value) {
            settings.setValue(key, value);
            settings.sync();
        };
    }

}

class TestCountryTheme : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCOMPARE(CountryThemeCatalog::instance().themeCount(), 64);
        QCOMPARE(CountryThemeCatalog::instance().galleryCount(), 63);
    }

    void detect_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("code");

        QTest::newRow("sweden") << QStringLiteral("Svecia") << QStringLiteral("se");
        QTest::newRow("vienna") << QStringLiteral("Вена-2") << QStringLiteral("at");
        QTest::newRow("kazakhstan") << QStringLiteral("Kazahi") << QStringLiteral("kz");
        QTest::newRow("petersburg") << QStringLiteral("Питер") << QStringLiteral("ru");
        QTest::newRow("frankfurt") << QStringLiteral("Frankfurt-1") << QStringLiteral("de");
        QTest::newRow("germany ru") << QStringLiteral("Германия-1") << QStringLiteral("de");
        QTest::newRow("amsterdam") << QStringLiteral("Amsterdam") << QStringLiteral("nl");
        QTest::newRow("netherlands") << QStringLiteral("Netherlands") << QStringLiteral("nl");
        QTest::newRow("nl code") << QStringLiteral("NL") << QStringLiteral("nl");
        QTest::newRow("nl russian") << QStringLiteral("Нидерланды") << QStringLiteral("nl");
        QTest::newRow("london") << QStringLiteral("London") << QStringLiteral("gb");
        QTest::newRow("uk") << QStringLiteral("UK-2") << QStringLiteral("gb");
        QTest::newRow("warsaw") << QStringLiteral("Варшава") << QStringLiteral("pl");
        QTest::newRow("paris") << QStringLiteral("Paris") << QStringLiteral("fr");
        QTest::newRow("helsinki") << QStringLiteral("Helsinki") << QStringLiteral("fi");
        QTest::newRow("delhi") << QStringLiteral("Нью-Дели") << QStringLiteral("in");
        QTest::newRow("tel aviv") << QStringLiteral("Тель-Авив") << QStringLiteral("il");
        QTest::newRow("hong kong") << QStringLiteral("Гонконг") << QStringLiteral("hk");
        QTest::newRow("charlotte") << QStringLiteral("Charlotte") << QStringLiteral("us");
        QTest::newRow("usa") << QStringLiteral("USA-1") << QStringLiteral("us");
        QTest::newRow("de code") << QStringLiteral("DE") << QStringLiteral("de");
        QTest::newRow("japan") << QStringLiteral("Japan") << QStringLiteral("jp");
        QTest::newRow("ukraine not uk") << QStringLiteral("Ukraine") << QStringLiteral("ua");
        QTest::newRow("tokyo") << QStringLiteral("Токио-1") << QStringLiteral("jp");
        QTest::newRow("dubai") << QStringLiteral("Dubai") << QStringLiteral("ae");
        QTest::newRow("sydney") << QStringLiteral("Sydney") << QStringLiteral("au");
        QTest::newRow("week") << QStringLiteral("Неделя-тест") << QString();
        QTest::newRow("swedbank") << QStringLiteral("Swedbank") << QString();
        QTest::newRow("plain") << QStringLiteral("test1") << QString();
        QTest::newRow("empty") << QString() << QString();
    }

    void detect()
    {
        QFETCH(QString, text);
        QFETCH(QString, code);
        QCOMPARE(CountryThemeCatalog::instance().detect(text), code);
    }

    void themesResolveAndAssetsDecode()
    {
        const QDir assets(QString::fromUtf8(COUNTRY_THEME_ASSET_DIR));
        QVERIFY2(assets.exists(), qPrintable(assets.absolutePath()));
        const CountryThemeCatalog &catalog = CountryThemeCatalog::instance();
        const QStringList codes = catalog.themeCodes();
        QCOMPARE(codes.size(), 64);
        QVERIFY(codes.contains(QStringLiteral("default")));
        QVERIFY(codes.contains(QStringLiteral("nl")));

        for (const QString &code : codes) {
            const CountryThemeEntry *entry = catalog.find(code);
            QVERIFY(entry);
            QVERIFY(entry->artwork);
            QVERIFY(!entry->nameEn.isEmpty());
            QVERIFY(!entry->nameRu.isEmpty());
            QVERIFY(entry->accent.startsWith(QLatin1Char('#')));
            QVERIFY(entry->accent2.startsWith(QLatin1Char('#')));
            QVERIFY(entry->glow.startsWith(QLatin1Char('#')));
            QVERIFY(entry->backgroundUrl.endsWith(QStringLiteral("bg_%1.jpg").arg(code)));
            QVERIFY(entry->heroineUrl.endsWith(QStringLiteral("heroine_%1.png").arg(code)));

            QImage background(assets.filePath(QStringLiteral("backgrounds/bg_%1.jpg").arg(code)));
            QImage heroine(assets.filePath(QStringLiteral("heroines/heroine_%1.png").arg(code)));
            QVERIFY2(!background.isNull(), qPrintable(code));
            QVERIFY2(!heroine.isNull(), qPrintable(code));
            QVERIFY(background.width() > 0);
            QVERIFY(heroine.height() > 0);

            if (code == QLatin1String("default")) {
                QVERIFY(entry->flagUrl.isEmpty());
                QVERIFY(!entry->gallery);
                continue;
            }
            QVERIFY(entry->gallery);
            QVERIFY(entry->flagUrl.endsWith(QStringLiteral("%1.png").arg(code)));
            QImage flag(assets.filePath(QStringLiteral("flags/%1.png").arg(code)));
            QVERIFY2(!flag.isNull(), qPrintable(code));
        }

        QImage bundledBackground(QStringLiteral(":/country_theme/backgrounds/bg_nl.jpg"));
        QImage bundledHeroine(QStringLiteral(":/country_theme/heroines/heroine_jp.png"));
        QImage bundledFlag(QStringLiteral(":/country_theme/flags/gb.png"));
        QVERIFY(!bundledBackground.isNull());
        QVERIFY(!bundledHeroine.isNull());
        QVERIFY(!bundledFlag.isNull());
        QCOMPARE(bundledBackground.format() != QImage::Format_Invalid, true);

        const QList<QByteArray> formats = QImageReader::supportedImageFormats();
        QVERIFY(formats.contains("jpeg") || formats.contains("jpg"));
        QVERIFY(formats.contains("png"));
    }

    void modePersistenceAndSwitch()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("settings.ini"));

        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            QCOMPARE(controller.mode(), QStringLiteral("full"));
            QVERIFY(controller.showArtwork());
            QVERIFY(controller.showHeroine());
            QVERIFY(controller.showBadge());

            controller.setMode(QStringLiteral("minimal"));
            QCOMPARE(controller.mode(), QStringLiteral("minimal"));
            QVERIFY(controller.showArtwork());
            QVERIFY(!controller.showHeroine());
            QVERIFY(controller.showBadge());

            controller.setMode(QStringLiteral("classic"));
            QCOMPARE(controller.mode(), QStringLiteral("classic"));
            QVERIFY(!controller.showArtwork());
            QVERIFY(!controller.showHeroine());
            QVERIFY(!controller.showBadge());
            QCOMPARE(settings.value(countryThemeModeKey).toString(), QStringLiteral("classic"));

            controller.setMode(QStringLiteral("nope"));
            QCOMPARE(controller.mode(), QStringLiteral("full"));
        }

        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            QCOMPARE(controller.mode(), QStringLiteral("full"));
            settings.setValue(countryThemeModeKey, QStringLiteral("bogus"));
        }

        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            QCOMPARE(controller.mode(), QStringLiteral("full"));
        }
    }

    void pinnedCountryOverridesAutomaticDetection()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("settings.ini"));
        QSettings settings(path, QSettings::IniFormat);
        CountryThemeController controller(reader(settings), writer(settings), nullptr);

        controller.noteServer(QStringLiteral("Frankfurt-1"), QStringLiteral("DE gateway"));
        QCOMPARE(controller.themeCode(), QStringLiteral("de"));
        QCOMPARE(controller.countryCode(), QStringLiteral("de"));
        QVERIFY(!controller.isPinned());

        controller.noteServer(QStringLiteral("Amnezia Premium"), QString());
        QCOMPARE(controller.themeCode(), QStringLiteral("default"));
        controller.noteServerCountry(QStringLiteral("DE"));
        QCOMPARE(controller.themeCode(), QStringLiteral("de"));
        QCOMPARE(controller.countryCode(), QStringLiteral("de"));
        controller.noteServerCountry(QStringLiteral("us-nyc"));
        QCOMPARE(controller.themeCode(), QStringLiteral("us"));
        controller.noteServerCountry(QString());
        controller.noteServer(QStringLiteral("Frankfurt-1"), QStringLiteral("DE gateway"));
        QCOMPARE(controller.themeCode(), QStringLiteral("de"));

        controller.pinCountry(QStringLiteral("ZZ"));
        controller.pinCountry(QStringLiteral("default"));
        QVERIFY(!controller.isPinned());
        QCOMPARE(controller.themeCode(), QStringLiteral("de"));

        controller.pinCountry(QStringLiteral("JP"));
        QVERIFY(controller.isPinned());
        QCOMPARE(controller.pinnedCode(), QStringLiteral("jp"));
        QCOMPARE(controller.themeCode(), QStringLiteral("jp"));
        QCOMPARE(settings.value(countryThemePinnedKey).toString(), QStringLiteral("jp"));

        controller.noteServer(QStringLiteral("Amsterdam"), QStringLiteral("Netherlands"));
        QCOMPARE(controller.themeCode(), QStringLiteral("jp"));

        controller.setVpnConnected(true);
        controller.noteExit(QStringLiteral("NL"), QStringLiteral("Amsterdam"), QStringLiteral("203.0.113.10"));
        QCOMPARE(controller.themeCode(), QStringLiteral("jp"));
        QCOMPARE(controller.badgeDetail(), QString());

        controller.clearPin();
        QVERIFY(!controller.isPinned());
        QCOMPARE(settings.value(countryThemePinnedKey).toString(), QString());
        QCOMPARE(controller.themeCode(), QStringLiteral("nl"));
        QCOMPARE(controller.countryCode(), QStringLiteral("nl"));
        QCOMPARE(controller.badgeDetail(), QStringLiteral("Amsterdam · 203.0.113.10"));

        controller.noteExit(QStringLiteral("zz"), QStringLiteral("Nowhere"), QStringLiteral("203.0.113.11"));
        QCOMPARE(controller.themeCode(), QStringLiteral("nl"));

        controller.noteServer(QStringLiteral("test1"), QString());
        controller.noteExit(QStringLiteral("is"), QStringLiteral("Reykjavik"), QStringLiteral("203.0.113.12"));
        QCOMPARE(controller.themeCode(), QStringLiteral("default"));
        QCOMPARE(controller.countryCode(), QStringLiteral("is"));
        QVERIFY(controller.flagUrl().endsWith(QStringLiteral("is.png")));
        controller.setUseRussianNames(false);
        QCOMPARE(controller.countryName(), QStringLiteral("Iceland"));
        controller.setUseRussianNames(true);
        QCOMPARE(controller.countryName(), QStringLiteral("Исландия"));

        controller.setVpnConnected(false);
        QCOMPARE(controller.badgeDetail(), QString());
        QCOMPARE(controller.themeCode(), QStringLiteral("default"));
        QCOMPARE(controller.countryCode(), QString());

        controller.pinCountry(QStringLiteral("se"));
        QCOMPARE(controller.themeCode(), QStringLiteral("se"));
    }

    void pinnedCountryPersists()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("settings.ini"));
        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            controller.noteServer(QStringLiteral("Japan"), QString());
            controller.pinCountry(QStringLiteral("se"));
            QCOMPARE(controller.themeCode(), QStringLiteral("se"));
        }
        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            controller.noteServer(QStringLiteral("Japan"), QString());
            QCOMPARE(controller.pinnedCode(), QStringLiteral("se"));
            QCOMPARE(controller.themeCode(), QStringLiteral("se"));
            controller.clearPin();
        }
        {
            QSettings settings(path, QSettings::IniFormat);
            CountryThemeController controller(reader(settings), writer(settings), nullptr);
            controller.noteServer(QStringLiteral("Japan"), QString());
            QVERIFY(!controller.isPinned());
            QCOMPARE(controller.themeCode(), QStringLiteral("jp"));
        }
    }

    void gallerySearch()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
        CountryThemeController controller(reader(settings), writer(settings), nullptr);
        QCOMPARE(controller.gallery(QString()).size(), 63);

        controller.setUseRussianNames(false);
        const QVariantList english = controller.gallery(QStringLiteral("japan"));
        QCOMPARE(english.size(), 1);
        QCOMPARE(english.first().toMap().value(QStringLiteral("code")).toString(), QStringLiteral("jp"));
        QCOMPARE(english.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Japan"));

        controller.setUseRussianNames(true);
        const QVariantList russian = controller.gallery(QStringLiteral("япон"));
        QCOMPARE(russian.size(), 1);
        QCOMPARE(russian.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Япония"));

        const QVariantList iso = controller.gallery(QStringLiteral("NL"));
        QCOMPARE(iso.size(), 1);
        QCOMPARE(iso.first().toMap().value(QStringLiteral("code")).toString(), QStringLiteral("nl"));
        QCOMPARE(controller.gallery(QStringLiteral("zzzz")).size(), 0);

        const QVariantMap preview = controller.themeByCode(QStringLiteral("de"));
        QCOMPARE(preview.value(QStringLiteral("code")).toString(), QStringLiteral("de"));
        QVERIFY(preview.value(QStringLiteral("background")).toString().endsWith(QStringLiteral("bg_de.jpg")));
        QVERIFY(preview.value(QStringLiteral("heroine")).toString().endsWith(QStringLiteral("heroine_de.png")));
        QVERIFY(controller.themeByCode(QStringLiteral("default")).isEmpty());
    }

    void exitLookupParsers()
    {
        const CountryThemeExitGeo ipwho = parseIpWhoBody(QByteArrayLiteral(
                "{\"success\":true,\"country_code\":\"JP\",\"city\":\"Tokyo\",\"ip\":\"203.0.113.10\"}"));
        QVERIFY(ipwho.ok);
        QCOMPARE(ipwho.countryCode, QStringLiteral("jp"));
        QCOMPARE(ipwho.city, QStringLiteral("Tokyo"));
        QCOMPARE(ipwho.ip, QStringLiteral("203.0.113.10"));

        QVERIFY(!parseIpWhoBody(QByteArrayLiteral("{\"success\":false,\"country_code\":\"JP\"}")).ok);
        QVERIFY(!parseIpWhoBody(QByteArrayLiteral("not-json")).ok);

        const CountryThemeExitGeo geojs = parseGeoJsBody(
                QByteArrayLiteral("{\"country_code\":\"de\",\"city\":\"Berlin\",\"ip\":\"203.0.113.11\"}"));
        QVERIFY(geojs.ok);
        QCOMPARE(geojs.countryCode, QStringLiteral("de"));
        QCOMPARE(geojs.city, QStringLiteral("Berlin"));

        const QDateTime now = QDateTime::fromString(QStringLiteral("2026-01-01T00:00:00Z"), Qt::ISODate);
        QVERIFY(exitLookupCacheFresh(now.addSecs(-89), now));
        QVERIFY(!exitLookupCacheFresh(now.addSecs(-90), now));
        QVERIFY(!exitLookupCacheFresh(QDateTime(), now));
    }
};

QTEST_MAIN(TestCountryTheme)
#include "testCountryTheme.moc"
