#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include "ru_bypass/ruTrafficCatalog.h"
#include "ru_bypass/ruTrafficPolicy.h"
#include "ru_bypass/ruTrafficSettings.h"

using namespace amnezia::ru_bypass;

class TestRuTraffic : public QObject
{
    Q_OBJECT

private slots:
    void defaultModeIsBypass()
    {
        QCOMPARE(modeFromStored(QVariant()), RuTrafficMode::Bypass);
        QCOMPARE(static_cast<int>(RuTrafficMode::Bypass), 0);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("empty.ini")), QSettings::IniFormat);
        QCOMPARE(RuTrafficSettings::read(settings), RuTrafficMode::Bypass);
    }

    void persistenceRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("settings.ini"));

        {
            QSettings settings(path, QSettings::IniFormat);
            QCOMPARE(RuTrafficSettings::read(settings), RuTrafficMode::Bypass);
            RuTrafficSettings::write(settings, RuTrafficMode::StrictBlock);
        }
        {
            QSettings settings(path, QSettings::IniFormat);
            QCOMPARE(RuTrafficSettings::read(settings), RuTrafficMode::StrictBlock);
            RuTrafficSettings::write(settings, RuTrafficMode::Off);
        }
        {
            QSettings settings(path, QSettings::IniFormat);
            QCOMPARE(RuTrafficSettings::read(settings), RuTrafficMode::Off);
            settings.remove(ruTrafficModeSettingsKey);
            QCOMPARE(RuTrafficSettings::read(settings), RuTrafficMode::Bypass);
        }

        QCOMPARE(modeFromStored(99), RuTrafficMode::Bypass);
    }

    void bypassMergesUserSitesWithoutClobberingThem()
    {
        QVERIFY(!RuTrafficCatalog::cidrs().isEmpty());
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));
        QVERIFY(RuTrafficCatalog::isRussianDomain(QStringLiteral("mail.ru")));
        QVERIFY(RuTrafficCatalog::isRussianDomain(QStringLiteral("gosuslugi.ru")));
        QVERIFY(RuTrafficCatalog::isRussianDomain(QStringLiteral("пример.рф")));
        QVERIFY(!RuTrafficCatalog::isRussianDomain(QStringLiteral("example.com")));
        QVERIFY(RuTrafficCatalog::androidPackages().contains(QStringLiteral("ru.sberbankmobile")));

        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::Bypass;
        request.routeMode = 2;
        request.sites = QStringList { QStringLiteral("1.2.3.4/32"), QStringLiteral("8.8.8.8/32") };
        request.appsRouteMode = 2;
        request.apps = QStringList { QStringLiteral("com.example.keep") };
        request.mergeAndroidPackages = true;
        request.vpnEndpoint = QStringLiteral("203.0.113.10");

        const RuSplitTunnelResult result = applyRuTraffic(request);

        QCOMPARE(result.routeMode, 2);
        QVERIFY(result.sites.contains(QStringLiteral("1.2.3.4/32")));
        QVERIFY(result.sites.contains(QStringLiteral("8.8.8.8/32")));
        QVERIFY(result.sites.contains(QStringLiteral("77.88.0.0/18")));
        QVERIFY(result.blockCidrs.isEmpty());
        QVERIFY(result.apps.contains(QStringLiteral("com.example.keep")));
        QVERIFY(result.apps.contains(QStringLiteral("ru.sberbankmobile")));
        QCOMPARE(result.apps.first(), QStringLiteral("com.example.keep"));
    }

    void forwardModeKeepsCustomSitesAndDropsCoveredRussianOnes()
    {
        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::Bypass;
        request.routeMode = 1;
        request.sites = QStringList { QStringLiteral("1.2.3.4/32"), QStringLiteral("77.88.8.8") };
        request.allowSiteSplit = true;

        const RuSplitTunnelResult result = applyRuTraffic(request);

        QCOMPARE(result.routeMode, 1);
        QVERIFY(result.sites.contains(QStringLiteral("1.2.3.4/32")));
        QVERIFY(!result.sites.contains(QStringLiteral("77.88.8.8")));
        QVERIFY(!result.bypassCidrs.isEmpty());
    }

    void offLeavesCustomRulesUntouched()
    {
        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::Off;
        request.routeMode = 1;
        request.sites = QStringList { QStringLiteral("9.9.9.9/32") };
        request.appsRouteMode = 1;
        request.apps = QStringList { QStringLiteral("com.example.keep") };
        request.mergeAndroidPackages = true;

        const RuSplitTunnelResult result = applyRuTraffic(request);

        QCOMPARE(result.routeMode, 1);
        QCOMPARE(result.sites, request.sites);
        QCOMPARE(result.appsRouteMode, 1);
        QCOMPARE(result.apps, request.apps);
        QVERIFY(result.bypassCidrs.isEmpty());
        QVERIFY(result.blockCidrs.isEmpty());
    }

    void strictBlockCidrsExcludeVpnEndpoint()
    {
        const QString endpoint = QStringLiteral("77.88.8.8");
        const QStringList blocked = strictBlockCidrs(endpoint);

        QVERIFY(!blocked.isEmpty());
        QVERIFY(!blocked.contains(QStringLiteral("77.88.0.0/18")));
        for (const QString &cidr : blocked)
            QVERIFY2(!cidrContains(cidr, endpoint), qPrintable(cidr));

        bool sawSibling = false;
        for (const QString &cidr : blocked) {
            if (cidr.startsWith(QStringLiteral("77.88.")))
                sawSibling = true;
        }
        QVERIFY(sawSibling);

        const QStringList untouched = strictBlockCidrs(QStringLiteral("203.0.113.10"));
        QVERIFY(untouched.contains(QStringLiteral("77.88.0.0/18")));
        QVERIFY(untouched.contains(QStringLiteral("5.45.192.0/18")));
    }

    void strictBlockDoesNotBypassOnAndroid()
    {
        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::StrictBlock;
        request.routeMode = 0;
        request.sites = QStringList { QStringLiteral("1.2.3.4/32") };
        request.excludeCidrsWhenStrict = false;
        request.allowSiteSplit = true;
        request.vpnEndpoint = QStringLiteral("203.0.113.10");

        const RuSplitTunnelResult result = applyRuTraffic(request);

        QCOMPARE(result.routeMode, 0);
        QCOMPARE(result.sites, request.sites);
        QVERIFY(result.bypassCidrs.isEmpty());
        QVERIFY(result.blockCidrs.contains(QStringLiteral("77.88.0.0/18")));
    }
};

QTEST_GUILESS_MAIN(TestRuTraffic)
#include "testRuTraffic.moc"
