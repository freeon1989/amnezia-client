#include <QElapsedTimer>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include "ru_bypass/ruSubnetList.h"
#include "ru_bypass/ruSubnetUpdater.h"
#include "ru_bypass/ruTrafficCatalog.h"
#include "ru_bypass/ruTrafficPolicy.h"
#include "ru_bypass/ruTrafficSettings.h"

using namespace amnezia::ru_bypass;

namespace
{

    QStringList makePublicCidrs(int count)
    {
        QStringList cidrs;
        cidrs.reserve(count);
        for (int index = 0; index < count; ++index) {
            const int second = (index >> 16) & 0xFF;
            const int third = (index >> 8) & 0xFF;
            const int fourth = index & 0xFF;
            cidrs.append(QStringLiteral("51.%1.%2.%3/32").arg(second).arg(third).arg(fourth));
        }
        return cidrs;
    }

    QStringList makeGappedCidrs(int count)
    {
        QStringList cidrs;
        cidrs.reserve(count);
        for (int index = 0; index < count; ++index) {
            const quint32 address = 0x33000000u + static_cast<quint32>(index) * 2u;
            cidrs.append(QStringLiteral("%1.%2.%3.%4/32")
                                 .arg((address >> 24) & 0xFFu)
                                 .arg((address >> 16) & 0xFFu)
                                 .arg((address >> 8) & 0xFFu)
                                 .arg(address & 0xFFu));
        }
        return cidrs;
    }

    bool listCovers(const QStringList &cidrs, const QString &address)
    {
        for (const QString &cidr : cidrs) {
            if (cidrContains(cidr, address))
                return true;
        }
        return false;
    }

    QByteArray documentBytes(const QStringList &cidrs, const QString &updatedAt = QStringLiteral("2026-12-12T03:15:00Z"))
    {
        RuSubnetDocument document;
        document.cidrs = cidrs;
        document.updatedAt = updatedAt;
        document.source = QStringLiteral("ripe");
        return ruSubnetDocumentToJson(document);
    }

}

class TestRuTraffic : public QObject
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        RuTrafficCatalog::clearCidrOverride();
    }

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

    void publicCidrValidationAndHash()
    {
        quint64 count = 0;
        QVERIFY(isPublicIpv4Cidr(QStringLiteral("77.88.0.0/18"), &count));
        QCOMPARE(count, 16384ull);
        QVERIFY(isPublicIpv4Cidr(QStringLiteral("51.0.0.0/32")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("10.0.0.0/8")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("127.0.0.1/32")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("169.254.0.0/16")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("172.16.0.0/12")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("192.168.0.0/16")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("100.64.0.0/10")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("192.0.2.0/24")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("224.0.0.0/4")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("240.0.0.0/4")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("0.0.0.0/8")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("51.0.0.1/24")));
        QVERIFY(!isPublicIpv4Cidr(QStringLiteral("not-a-cidr")));
        QCOMPARE(ruSubnetSha256({ QStringLiteral("51.0.0.0/32") }),
                 QStringLiteral("bc2a543dc91430f8217d97e97f7bd3902de3beb85ee81984d6e3792647e5cfd9"));
    }

    void parserRejectsShortCorruptAndMismatchedLists()
    {
        const QStringList enough = makePublicCidrs(ruSubnetMinimumCount);
        const QByteArray valid = documentBytes(enough);
        const RuSubnetDocument parsed = parseRuSubnetJson(valid);
        QVERIFY(parsed.valid);
        QCOMPARE(parsed.cidrs, enough);
        QCOMPARE(parsed.updatedAt, QStringLiteral("2026-12-12T03:15:00Z"));
        QCOMPARE(parsed.source, QStringLiteral("ripe"));
        QCOMPARE(parsed.ipCount, static_cast<qint64>(ruSubnetMinimumCount));

        QStringList shortList = enough;
        shortList.removeLast();
        QVERIFY(!parseRuSubnetJson(documentBytes(shortList)).valid);

        QStringList poisoned = enough;
        poisoned[10] = QStringLiteral("10.0.0.0/8");
        QVERIFY(!parseRuSubnetJson(documentBytes(poisoned)).valid);

        QByteArray badHash = valid;
        badHash.replace("51.0.0.0/32", "51.0.0.1/32");
        QVERIFY(!parseRuSubnetJson(badHash).valid);
        QVERIFY(!parseRuSubnetJson(QByteArray("{")).valid);

        QString text;
        for (const QString &cidr : enough)
            text += cidr + QLatin1Char('\n');
        text += QStringLiteral("# comment\n");
        const RuSubnetDocument fromText = parseRuSubnetText(text, QStringLiteral("2026-12-12T03:15:00Z"));
        QVERIFY(fromText.valid);
        QCOMPARE(fromText.cidrs, enough);

        text += QStringLiteral("192.168.0.0/16\n");
        QVERIFY(!parseRuSubnetText(text).valid);
    }

    void cacheRoundTripAndFallbackSelection()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QStringList enough = makePublicCidrs(ruSubnetMinimumCount);
        const QByteArray bytes = documentBytes(enough, QStringLiteral("2026-12-12T03:15:00Z"));
        QVERIFY(saveRuSubnetCache(directory.path(), bytes));
        QCOMPARE(readRuSubnetCache(directory.path()), bytes);
        QVERIFY(!ruSubnetCacheIsStale(directory.path(), QDateTime::currentDateTimeUtc()));
        QVERIFY(ruSubnetCacheIsStale(directory.path(), QDateTime::currentDateTimeUtc().addDays(2)));
        QVERIFY(ruSubnetCacheIsStale(QString(), QDateTime::currentDateTimeUtc()));

        const RuSubnetDocument cached = parseRuSubnetJson(readRuSubnetCache(directory.path()));
        const QStringList builtin = { QStringLiteral("77.88.0.0/18") };
        const RuSubnetSelection fromCache = selectRuSubnetList(RuSubnetDocument(), cached, builtin);
        QCOMPARE(fromCache.origin, RuSubnetOrigin::Cached);
        QCOMPARE(fromCache.cidrs, enough);
        QCOMPARE(ruSubnetOriginKey(fromCache.origin), QStringLiteral("cached"));

        const RuSubnetSelection fresh = selectRuSubnetList(cached, cached, builtin);
        QCOMPARE(fresh.origin, RuSubnetOrigin::Updated);
        QCOMPARE(fresh.updatedAt, QStringLiteral("2026-12-12T03:15:00Z"));

        QFile broken(directory.filePath(QStringLiteral("ru-subnets.json")));
        QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
        broken.write("{");
        broken.close();
        const RuSubnetDocument brokenDocument = parseRuSubnetJson(readRuSubnetCache(directory.path()));
        const RuSubnetSelection fallback = selectRuSubnetList(RuSubnetDocument(), brokenDocument, builtin);
        QCOMPARE(fallback.origin, RuSubnetOrigin::BuiltIn);
        QCOMPARE(fallback.cidrs, builtin);
    }

    void updaterKeepsLastGoodListAndBuiltinFallback()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QCOMPARE(readRuSubnetAutoUpdate(directory.path()), true);

        RuSubnetUpdater updater;
        updater.setCacheDirectory(directory.path());
        QCOMPARE(updater.autoUpdateEnabled(), true);
        QCOMPARE(updater.source(), QStringLiteral("builtin"));
        QCOMPARE(updater.updateStatus(), QStringLiteral("idle"));
        QVERIFY(updater.subnetCount() > 0);
        QVERIFY(updater.subnetCount() < ruSubnetMinimumCount);
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));

        QVERIFY(!updater.applyDownloadedJson(QByteArray("{")));
        QCOMPARE(updater.source(), QStringLiteral("builtin"));
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));

        const QStringList enough = makePublicCidrs(ruSubnetMinimumCount);
        QVERIFY(updater.applyDownloadedJson(documentBytes(enough)));
        QCOMPARE(updater.source(), QStringLiteral("updated"));
        QCOMPARE(updater.lastUpdated(), QStringLiteral("2026-12-12T03:15:00Z"));
        QCOMPARE(updater.subnetCount(), ruSubnetMinimumCount);
        QCOMPARE(RuTrafficCatalog::cidrs(), enough);

        QByteArray tampered = documentBytes(enough);
        tampered.replace("51.0.0.0/32", "51.0.0.1/32");
        QVERIFY(!updater.applyDownloadedJson(tampered));
        QCOMPARE(RuTrafficCatalog::cidrs().first(), enough.first());

        RuSubnetUpdater reloaded;
        reloaded.setCacheDirectory(directory.path());
        QCOMPARE(reloaded.source(), QStringLiteral("cached"));
        QCOMPARE(reloaded.subnetCount(), ruSubnetMinimumCount);
        QCOMPARE(reloaded.lastUpdated(), QStringLiteral("2026-12-12T03:15:00Z"));
        QCOMPARE(RuTrafficCatalog::cidrs(), enough);

        updater.setAutoUpdateEnabled(false);
        QCOMPARE(updater.autoUpdateEnabled(), false);
        QCOMPARE(readRuSubnetAutoUpdate(directory.path()), false);
        QCOMPARE(updater.source(), QStringLiteral("builtin"));
        QCOMPARE(updater.subnetCount(), RuTrafficCatalog::builtinCidrs().size());
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));
        QVERIFY(!RuTrafficCatalog::cidrs().contains(enough.first()));

        RuSubnetUpdater persisted;
        persisted.setCacheDirectory(directory.path());
        QCOMPARE(persisted.autoUpdateEnabled(), false);
        QCOMPARE(persisted.source(), QStringLiteral("builtin"));
        QVERIFY(!RuTrafficCatalog::cidrs().contains(enough.first()));

        persisted.setAutoUpdateEnabled(true);
        QCOMPARE(persisted.autoUpdateEnabled(), true);
        QCOMPARE(persisted.source(), QStringLiteral("cached"));
        QCOMPARE(persisted.subnetCount(), ruSubnetMinimumCount);
        QCOMPARE(RuTrafficCatalog::cidrs().first(), enough.first());

        QFile broken(directory.filePath(QStringLiteral("ru-subnets.json")));
        QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
        broken.write("[]");
        broken.close();
        RuSubnetUpdater brokenCache;
        brokenCache.setCacheDirectory(directory.path());
        QCOMPARE(brokenCache.source(), QStringLiteral("builtin"));
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));
        QVERIFY(!RuTrafficCatalog::cidrs().contains(enough.first()));
    }

    void adjacentCidrsCollapseWithoutAddingAddresses()
    {
        RuTrafficCatalog::replaceCidrs(makePublicCidrs(8192));
        const QStringList collapsed = strictBlockCidrs(QStringLiteral("203.0.113.10"));
        QCOMPARE(collapsed, QStringList { QStringLiteral("51.0.0.0/19") });

        const QStringList punched = strictBlockCidrs(QStringLiteral("51.0.0.1"));
        QVERIFY(!listCovers(punched, QStringLiteral("51.0.0.1")));
        QVERIFY(listCovers(punched, QStringLiteral("51.0.0.0")));
        QVERIFY(listCovers(punched, QStringLiteral("51.0.31.255")));
        QVERIFY(!listCovers(punched, QStringLiteral("51.0.32.0")));
    }

    void largeGappedListStaysExactAndAppliesQuickly()
    {
        const QStringList cidrs = makeGappedCidrs(9000);
        RuTrafficCatalog::replaceCidrs(cidrs);

        QElapsedTimer timer;
        timer.start();
        const QStringList blocked = strictBlockCidrs(QStringLiteral("203.0.113.10"));
        const qint64 elapsed = timer.elapsed();
        QVERIFY2(elapsed < 2000, qPrintable(QStringLiteral("strictBlockCidrs took %1 ms").arg(elapsed)));
        QCOMPARE(blocked.size(), cidrs.size());
        QVERIFY(listCovers(blocked, QStringLiteral("51.0.0.0")));
        QVERIFY(!listCovers(blocked, QStringLiteral("51.0.0.1")));
        QVERIFY(blocked.contains(cidrs.last()));

        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::Bypass;
        request.routeMode = 0;
        request.sites = QStringList { QStringLiteral("1.2.3.4/32") };
        request.vpnEndpoint = QStringLiteral("203.0.113.10");
        timer.restart();
        const RuSplitTunnelResult result = applyRuTraffic(request);
        const qint64 applyElapsed = timer.elapsed();
        QVERIFY2(applyElapsed < 2000, qPrintable(QStringLiteral("applyRuTraffic took %1 ms").arg(applyElapsed)));
        QCOMPARE(result.routeMode, 2);
        QCOMPARE(result.sites.size(), cidrs.size() + 1);
        QCOMPARE(result.sites.first(), QStringLiteral("1.2.3.4/32"));
        QCOMPARE(result.bypassCidrs.size(), cidrs.size());
        QVERIFY(result.blockCidrs.isEmpty());

        const QStringList punched = strictBlockCidrs(QStringLiteral("51.0.0.0"));
        QCOMPARE(punched.size(), cidrs.size() - 1);
        QVERIFY(!listCovers(punched, QStringLiteral("51.0.0.0")));
        QVERIFY(listCovers(punched, QStringLiteral("51.0.0.2")));
    }

    void wireGuardFamilyKeepsDaemonExclusionRoutesAfterConnect()
    {
        QVERIFY(!ruBypassNeedsConnectedRouteRewrite(true));
        QVERIFY(ruBypassNeedsConnectedRouteRewrite(false));

        RuSplitTunnelRequest request;
        request.mode = RuTrafficMode::Bypass;
        request.routeMode = 0;
        request.vpnEndpoint = QStringLiteral("203.0.113.10");
        const RuSplitTunnelResult result = applyRuTraffic(request);
        QCOMPARE(result.routeMode, 2);
        QVERIFY(!result.sites.isEmpty());
        QCOMPARE(result.bypassCidrs, result.sites);
        QVERIFY(result.sites.contains(QStringLiteral("77.88.0.0/18")));
    }

    void catalogOverrideIsACopyAndRestoresBuiltin()
    {
        const QStringList replacement = { QStringLiteral("51.0.0.0/32"), QStringLiteral("51.0.0.1/32") };
        RuTrafficCatalog::replaceCidrs(replacement);
        QStringList copy = RuTrafficCatalog::cidrs();
        copy.append(QStringLiteral("9.9.9.9/32"));
        QCOMPARE(RuTrafficCatalog::cidrs(), replacement);
        RuTrafficCatalog::clearCidrOverride();
        QVERIFY(RuTrafficCatalog::cidrs().contains(QStringLiteral("77.88.0.0/18")));
        QCOMPARE(RuTrafficCatalog::cidrs(), RuTrafficCatalog::builtinCidrs());
    }
};

QTEST_GUILESS_MAIN(TestRuTraffic)
#include "testRuTraffic.moc"
