#include "app_monitor/appTrafficModel.h"

#include <QTemporaryFile>
#include <QtTest>

using namespace amnezia::app_monitor;

namespace
{

    QStringList packages()
    {
        return readListFile(QStringLiteral(RU_ANDROID_PACKAGES_FILE));
    }

    QStringList processes()
    {
        return readListFile(QStringLiteral(RU_WINDOWS_PROCESSES_FILE));
    }

    ConnectionRecord flow(const QString &appId, const QString &name, const QString &destination, bool viaTunnel,
                          const QString &hostname = {})
    {
        ConnectionRecord record;
        record.appId = appId;
        record.appName = name;
        record.destination = destination;
        record.hostname = hostname;
        record.viaTunnel = viaTunnel;
        record.proto = QStringLiteral("tcp");
        return record;
    }

}

class TestAppMonitor : public QObject
{
    Q_OBJECT

private slots:
    void listFileSkipsCommentsAndBlanks()
    {
        QTemporaryFile file;
        QVERIFY(file.open());
        file.write("# comment\n\nru.ozon.app.android\n  \ncom.vkontakte.android\n");
        file.flush();
        QCOMPARE(readListFile(file.fileName()),
                 QStringList({ QStringLiteral("ru.ozon.app.android"), QStringLiteral("com.vkontakte.android") }));
    }

    void builtinCatalogsContainKnownRuApps()
    {
        const QStringList androidPackages = packages();
        const QStringList windowsProcesses = processes();
        QVERIFY(androidPackages.contains(QStringLiteral("ru.ozon.app.android")));
        QVERIFY(androidPackages.contains(QStringLiteral("ru.sberbankmobile")));
        QVERIFY(androidPackages.contains(QStringLiteral("com.wildberries.ru")));
        QVERIFY(windowsProcesses.contains(QStringLiteral("ozon.exe")));
        QVERIFY(windowsProcesses.contains(QStringLiteral("tinkoff.exe")));
        QVERIFY(windowsProcesses.contains(QStringLiteral("wildberries.exe")));
        QVERIFY(windowsProcesses.contains(QStringLiteral("sberbank.exe")));
    }

    void probeRulesMatchHostsNotLookalikes()
    {
        QVERIFY(isProbeTarget(QStringLiteral("facebook.com")));
        QVERIFY(isProbeTarget(QStringLiteral("WWW.Facebook.com")));
        QVERIFY(isProbeTarget(QStringLiteral("facebook.com:443")));
        QVERIFY(isProbeTarget(QStringLiteral("https://m.facebook.com/watch")));
        QVERIFY(isProbeTarget(QStringLiteral("instagram.com")));
        QVERIFY(isProbeTarget(QStringLiteral("cdn.instagram.com")));
        QVERIFY(isProbeTarget(QStringLiteral("x.com")));
        QVERIFY(isProbeTarget(QStringLiteral("api.x.com")));
        QVERIFY(isProbeTarget(QStringLiteral("twitter.com")));
        QVERIFY(isProbeTarget(QStringLiteral("youtube.com")));
        QVERIFY(isProbeTarget(QStringLiteral("youtu.be")));
        QVERIFY(isProbeTarget(QStringLiteral("accounts.google.com")));
        QVERIFY(isProbeTarget(QStringLiteral("api.ipify.org")));
        QVERIFY(isProbeTarget(QStringLiteral("2ip.ru")));
        QVERIFY(isProbeTarget(QStringLiteral("ifconfig.me")));
        QVERIFY(isProbeTarget(QStringLiteral("icanhazip.com")));
        QVERIFY(isProbeTarget(QStringLiteral("stun.l.google.com")));
        QVERIFY(isProbeTarget(QStringLiteral("turn.example.net")));
        QVERIFY(isProbeTarget(QStringLiteral("webrtc.example.net")));

        QVERIFY(!isProbeTarget(QStringLiteral("netflix.com")));
        QVERIFY(!isProbeTarget(QStringLiteral("box.com")));
        QVERIFY(!isProbeTarget(QStringLiteral("notfacebook.com")));
        QVERIFY(!isProbeTarget(QStringLiteral("facebook.com.example")));
        QVERIFY(!isProbeTarget(QStringLiteral("203.0.113.10")));
        QVERIFY(!isProbeTarget(QStringLiteral("203.0.113.10:443")));
        QVERIFY(!isProbeTarget(QStringLiteral("192.0.2.55")));
        QVERIFY(!isProbeTarget(QString()));
    }

    void ruAppMatchingUsesPackageOrExeName()
    {
        const QStringList androidPackages = packages();
        const QStringList windowsProcesses = processes();
        QVERIFY(isKnownRuApp(QStringLiteral("ru.ozon.app.android"), QStringLiteral("Ozon"), androidPackages,
                             windowsProcesses));
        QVERIFY(isKnownRuApp(QStringLiteral("C:/Program Files/Ozon/ozon.exe"), QStringLiteral("ozon.exe"),
                             androidPackages, windowsProcesses));
        QVERIFY(isKnownRuApp(QStringLiteral("C:\\Program Files\\Tinkoff\\Tinkoff.exe"), QStringLiteral("Tinkoff"),
                             androidPackages, windowsProcesses));
        QVERIFY(!isKnownRuApp(QStringLiteral("C:/Windows/notepad.exe"), QStringLiteral("notepad.exe"), androidPackages,
                              windowsProcesses));
        QVERIFY(!isKnownRuApp(QStringLiteral("com.example.browser"), QStringLiteral("Browser"), androidPackages,
                              windowsProcesses));
        QVERIFY(isUserWatched(QStringLiteral("C:/Apps/bank.exe"), { QStringLiteral("c:/apps/bank.exe") }));
        QVERIFY(!isUserWatched(QStringLiteral("C:/Apps/bank.exe"), { QStringLiteral("C:/Apps/other.exe") }));
    }

    void sameAppIdIgnoresCaseAndSlashes()
    {
        QVERIFY(sameAppId(QStringLiteral("C:\\Program Files\\Ozon\\ozon.exe"),
                          QStringLiteral("c:/program files/ozon/ozon.exe")));
        QVERIFY(!sameAppId(QStringLiteral("ozon.exe"), QStringLiteral("C:/Program Files/Ozon/ozon.exe")));
    }

    void snapshotParserRejectsGarbageAndKeepsRows()
    {
        const SnapshotParse broken = parseConnectionSnapshot(QByteArrayLiteral("not-json"));
        QVERIFY(!broken.supported);
        QCOMPARE(broken.limitation, QStringLiteral("unreadable"));
        QVERIFY(broken.connections.isEmpty());

        const SnapshotParse empty = parseConnectionSnapshot(QByteArray());
        QVERIFY(!empty.supported);

        const SnapshotParse parsed = parseConnectionSnapshot(
                QByteArrayLiteral("{\"supported\":true,\"platform\":\"windows\",\"connections\":["
                                  "{\"appId\":\"C:/Program Files/Ozon/ozon.exe\",\"appName\":\"ozon.exe\","
                                  "\"destination\":\"203.0.113.10\",\"viaTunnel\":true,\"proto\":\"tcp\"},"
                                  "{\"appName\":\"missing-id\"}"
                                  "]}"));
        QVERIFY(parsed.supported);
        QCOMPARE(parsed.platform, QStringLiteral("windows"));
        QCOMPARE(parsed.connections.size(), 1);
        QCOMPARE(parsed.connections.at(0).appId, QStringLiteral("C:/Program Files/Ozon/ozon.exe"));
        QVERIFY(parsed.connections.at(0).viaTunnel);
        QCOMPARE(parsed.connections.at(0).destination, QStringLiteral("203.0.113.10"));

        const SnapshotParse unsupported = parseConnectionSnapshot(
                QByteArrayLiteral("{\"supported\":false,\"platform\":\"linux\",\"limitation\":\"desktop\"}"));
        QVERIFY(!unsupported.supported);
        QCOMPARE(unsupported.limitation, QStringLiteral("desktop"));
    }

    void probeFlagRequiresWatchedAppOnTheTunnel()
    {
        const QString ozon = QStringLiteral("C:/Program Files/Ozon/ozon.exe");
        const QString chrome = QStringLiteral("C:/Program Files/Chrome/chrome.exe");
        ClassifyRequest request;
        request.androidPackages = packages();
        request.windowsProcesses = processes();
        request.connections = {
            flow(ozon, QStringLiteral("ozon.exe"), QStringLiteral("www.facebook.com"), true),
            flow(ozon, QStringLiteral("ozon.exe"), QStringLiteral("203.0.113.10"), false),
            flow(chrome, QStringLiteral("chrome.exe"), QStringLiteral("instagram.com"), true),
            flow(QStringLiteral("C:/Apps/notes.exe"), QStringLiteral("notes.exe"), QStringLiteral("x.com"), true),
        };
        request.userWatchedIds = { QStringLiteral("C:/Apps/notes.exe") };

        const QVector<AppTrafficRow> rows = classifyAppTraffic(request);
        QCOMPARE(rows.size(), 3);

        const AppTrafficRow *ozonRow = nullptr;
        const AppTrafficRow *chromeRow = nullptr;
        const AppTrafficRow *notesRow = nullptr;
        for (const AppTrafficRow &row : rows) {
            if (row.appName == QLatin1String("ozon.exe"))
                ozonRow = &row;
            if (row.appName == QLatin1String("chrome.exe"))
                chromeRow = &row;
            if (row.appName == QLatin1String("notes.exe"))
                notesRow = &row;
        }
        QVERIFY(ozonRow);
        QVERIFY(chromeRow);
        QVERIFY(notesRow);

        QVERIFY(ozonRow->catalogWatched);
        QVERIFY(ozonRow->watched);
        QVERIFY(ozonRow->probe);
        QVERIFY(ozonRow->viaTunnel);
        QVERIFY(ozonRow->direct);
        QCOMPARE(ozonRow->probeTargets, QStringList({ QStringLiteral("www.facebook.com") }));
        QVERIFY(ozonRow->destinations.contains(QStringLiteral("www.facebook.com")));
        QVERIFY(ozonRow->destinations.contains(QStringLiteral("203.0.113.10")));

        QVERIFY(!chromeRow->watched);
        QVERIFY(!chromeRow->probe);
        QVERIFY(chromeRow->viaTunnel);

        QVERIFY(notesRow->userWatched);
        QVERIFY(!notesRow->catalogWatched);
        QVERIFY(notesRow->probe);
        QCOMPARE(notesRow->probeTargets, QStringList({ QStringLiteral("x.com") }));
        QCOMPARE(rows.at(0).probe, true);
    }

    void directProbeAndBareIpStayQuiet()
    {
        ClassifyRequest request;
        request.androidPackages = packages();
        request.windowsProcesses = processes();
        request.connections = {
            flow(QStringLiteral("ru.ozon.app.android"), QStringLiteral("Ozon"), QStringLiteral("youtube.com"), false),
            flow(QStringLiteral("ru.ozon.app.android"), QStringLiteral("Ozon"), QStringLiteral("198.51.100.20"), true),
            flow(QStringLiteral("ru.ozon.app.android"), QStringLiteral("Ozon"), QStringLiteral("192.0.2.55"), true,
                 QStringLiteral("stun.l.google.com")),
        };
        const QVector<AppTrafficRow> rows = classifyAppTraffic(request);
        QCOMPARE(rows.size(), 1);
        QVERIFY(rows.at(0).catalogWatched);
        QVERIFY(rows.at(0).probe);
        QCOMPARE(rows.at(0).probeTargets, QStringList({ QStringLiteral("stun.l.google.com") }));
        QVERIFY(!rows.at(0).probeTargets.contains(QStringLiteral("youtube.com")));
        QVERIFY(!rows.at(0).probeTargets.contains(QStringLiteral("198.51.100.20")));
    }

    void installedPhoneAppsStayVisibleWithoutConnections()
    {
        ClassifyRequest request;
        request.idleAppIds = { QStringLiteral("ru.sberbankmobile"), QStringLiteral("com.example.browser") };
        request.idleNames = { QStringLiteral("Sber"), QStringLiteral("Browser") };
        request.bypassedAppIds = { QStringLiteral("ru.sberbankmobile") };
        request.androidPackages = packages();
        request.windowsProcesses = processes();

        const QVector<AppTrafficRow> rows = classifyAppTraffic(request);
        QCOMPARE(rows.size(), 2);

        const AppTrafficRow *sber = nullptr;
        const AppTrafficRow *browser = nullptr;
        for (const AppTrafficRow &row : rows) {
            if (row.appId == QLatin1String("ru.sberbankmobile"))
                sber = &row;
            if (row.appId == QLatin1String("com.example.browser"))
                browser = &row;
        }
        QVERIFY(sber);
        QVERIFY(browser);
        QVERIFY(sber->bypassed);
        QVERIFY(!sber->active);
        QVERIFY(sber->catalogWatched);
        QCOMPARE(sber->appName, QStringLiteral("Sber"));
        QVERIFY(!browser->bypassed);
        QVERIFY(!browser->active);
        QCOMPARE(browser->appName, QStringLiteral("Browser"));

        const QVector<AppTrafficRow> again = classifyAppTraffic(request);
        QVERIFY(again == rows);
    }

    void bypassedAndIdleAppsStayInTheList()
    {
        ClassifyRequest request;
        request.bypassedAppIds = { QStringLiteral("c:/program files/ozon/ozon.exe") };
        request.idleAppIds = { QStringLiteral("C:/Program Files/Ozon/ozon.exe"), QStringLiteral("com.example.bank") };
        request.idleNames = { QStringLiteral("Ozon"), QStringLiteral("Bank") };
        request.userWatchedIds = { QStringLiteral("com.example.bank") };
        request.connections = { flow(QStringLiteral("C:\\Program Files\\Ozon\\ozon.exe"), QStringLiteral("ozon.exe"),
                                     QStringLiteral("192.0.2.10"), true) };

        const QVector<AppTrafficRow> rows = classifyAppTraffic(request);
        QCOMPARE(rows.size(), 2);
        bool sawOzon = false;
        bool sawBank = false;
        for (const AppTrafficRow &row : rows) {
            if (sameAppId(row.appId, QStringLiteral("C:/Program Files/Ozon/ozon.exe"))) {
                sawOzon = true;
                QVERIFY(row.bypassed);
                QVERIFY(row.active);
                QVERIFY(row.viaTunnel);
            }
            if (row.appId == QLatin1String("com.example.bank")) {
                sawBank = true;
                QVERIFY(!row.active);
                QVERIFY(row.userWatched);
                QVERIFY(!row.bypassed);
                QCOMPARE(row.appName, QStringLiteral("Bank"));
            }
        }
        QVERIFY(sawOzon);
        QVERIFY(sawBank);
    }

    void bypassFollowsSplitMode()
    {
        const QString app = QStringLiteral("C:/Apps/bank.exe");
        QVERIFY(!appIsBypassed(app, false, 2, { app }, {}));
        QVERIFY(!appIsBypassed(app, false, 1, {}, { QStringLiteral("C:/Apps/other.exe") }));
        QVERIFY(!appIsBypassed(app, true, 0, { app }, {}));
        QVERIFY(appIsBypassed(app, true, 2, { QStringLiteral("c:/apps/bank.exe") }, {}));
        QVERIFY(!appIsBypassed(app, true, 2, {}, {}));
        QVERIFY(!appIsBypassed(QStringLiteral("C:/Apps/other.exe"), true, 2, { app }, {}));
        QVERIFY(!appIsBypassed(app, true, 1, {}, { app }));
        QVERIFY(appIsBypassed(QStringLiteral("C:/Apps/other.exe"), true, 1, {}, { app }));
        QVERIFY(!appIsBypassed(QStringLiteral("C:/Apps/other.exe"), true, 1, {}, {}));
    }
};

QTEST_MAIN(TestAppMonitor)
#include "testAppMonitor.moc"
