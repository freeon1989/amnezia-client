#include <QString>
#include <QtTest>

#include "core/utils/stringListUnique.h"
#include "platforms/windows/daemon/windowsSideBySideNames.h"

class TestWindowsSideBySideNames : public QObject
{
    Q_OBJECT

private slots:
    void productNamesDoNotCollideWithAmnezia()
    {
        QCOMPARE(QString::fromLatin1(windows_side_by_side::kProductName), QStringLiteral("FreeonVPN"));
        QVERIFY(QString::fromLatin1(windows_side_by_side::kServiceName)
                != QString::fromLatin1(windows_side_by_side::kForeignServiceName));
        QVERIFY(QString::fromLatin1(windows_side_by_side::kSplitTunnelServiceName)
                != QString::fromLatin1(windows_side_by_side::kForeignSplitTunnelServiceName));
        QVERIFY(QString::fromLatin1(windows_side_by_side::kTunnelServiceName)
                != QString::fromLatin1(windows_side_by_side::kForeignTunnelServiceName));
        QVERIFY(QString::fromLatin1(windows_side_by_side::kInterfaceName)
                != QString::fromLatin1(windows_side_by_side::kForeignProductName));
        QVERIFY(!QString::fromLatin1(windows_side_by_side::kIpcUrl).contains(QStringLiteral("AmneziaVPN")));
        QVERIFY(!QString::fromLatin1(windows_side_by_side::kTunnelPipe).contains(QStringLiteral("AmneziaVPN")));
        QCOMPARE(QString::fromLatin1(windows_side_by_side::kDaemonPipe), QStringLiteral("\\\\.\\pipe\\FreeonVPN"));
        QVERIFY(QString::fromLatin1(windows_side_by_side::kDaemonPipe)
                != QString::fromLatin1(windows_side_by_side::kForeignDaemonPipe));
        QCOMPARE(QString::fromLatin1(windows_side_by_side::kSharedSplitTunnelDevice),
                 QStringLiteral("MULLVADSPLITTUNNEL"));
        QCOMPARE(QString::fromLatin1(windows_side_by_side::kSharedSplitTunnelDriverFile),
                 QStringLiteral("mullvad-split-tunnel.sys"));
    }

    void foreignOwnerBlocksSharedSplitTunnelDevice()
    {
        QVERIFY(windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(true, false, false, false));
        QVERIFY(windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(true, true, true, false));
        QVERIFY(windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(false, false, false, true));
        QVERIFY(!windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(false, false, false, false));
        QVERIFY(!windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(true, true, false, false));
        QVERIFY(!windows_side_by_side::splitTunnelDeviceBlockedByForeignOwner(false, true, true, false));
    }

    void uniquePreservingOrderKeepsFirstOccurrence()
    {
        const QStringList input { QStringLiteral("51.0.0.0/32"), QStringLiteral("51.0.0.2/32"),
                                  QStringLiteral("51.0.0.0/32"), QStringLiteral("51.0.0.4/32") };
        const QStringList unique = uniquePreservingOrder(input);
        QCOMPARE(unique.size(), 3);
        QCOMPARE(unique.at(0), QStringLiteral("51.0.0.0/32"));
        QCOMPARE(unique.at(1), QStringLiteral("51.0.0.2/32"));
        QCOMPARE(unique.at(2), QStringLiteral("51.0.0.4/32"));
    }
};

QTEST_MAIN(TestWindowsSideBySideNames)
#include "testWindowsSideBySideNames.moc"
