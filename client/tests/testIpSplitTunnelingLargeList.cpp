#include <QElapsedTimer>
#include <QPair>
#include <QStringList>
#include <QVector>
#include <QtTest>

#include "ui/models/ipSplitTunnelingModel.h"

class TestIpSplitTunnelingLargeList : public QObject
{
    Q_OBJECT

private slots:
    void updateModelWithDailyBypassSizedListIsFast()
    {
        constexpr int kSubnetCount = 8700;
        QVector<QPair<QString, QStringList>> sites;
        sites.reserve(kSubnetCount);
        for (int index = 0; index < kSubnetCount; ++index) {
            const quint32 address = 0x33000000u + static_cast<quint32>(index) * 2u;
            const QString cidr = QStringLiteral("%1.%2.%3.%4/32")
                                         .arg((address >> 24) & 0xFFu)
                                         .arg((address >> 16) & 0xFFu)
                                         .arg((address >> 8) & 0xFFu)
                                         .arg(address & 0xFFu);
            sites.append(qMakePair(cidr, QStringList()));
        }

        IpSplitTunnelingModel model;
        QElapsedTimer timer;
        timer.start();
        model.updateModel(sites);
        const qint64 elapsed = timer.elapsed();

        QCOMPARE(model.rowCount(), kSubnetCount);
        QCOMPARE(model.data(model.index(0, 0), IpSplitTunnelingModel::UrlRole).toString(), sites.first().first);
        QCOMPARE(model.data(model.index(kSubnetCount - 1, 0), IpSplitTunnelingModel::UrlRole).toString(),
                 sites.last().first);
        QVERIFY2(elapsed < 500, qPrintable(QStringLiteral("updateModel took %1 ms").arg(elapsed)));
    }
};

QTEST_MAIN(TestIpSplitTunnelingLargeList)
#include "testIpSplitTunnelingLargeList.moc"
