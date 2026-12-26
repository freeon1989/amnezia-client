#include <QJsonObject>
#include <QTest>

#include "core/utils/serverEndpoint.h"

using namespace amnezia;

class TestServerEndpoint : public QObject
{
    Q_OBJECT

private slots:
    void countryWithoutAddressHasNoEndpoint()
    {
        QJsonObject country;
        country.insert(QStringLiteral("server_country_code"), QStringLiteral("ca"));
        country.insert(QStringLiteral("server_country_name"), QStringLiteral("Canada"));
        QVERIFY(!endpointFromCountryObject(country).isValid());
    }

    void countryHostWithoutPortHasNoEndpoint()
    {
        QJsonObject country;
        country.insert(QStringLiteral("host"), QStringLiteral("vpn.example.test"));
        QVERIFY(!endpointFromCountryObject(country).isValid());
    }

    void countryHostAndPortAreRead()
    {
        QJsonObject country;
        country.insert(QStringLiteral("host"), QStringLiteral("vpn.example.test"));
        country.insert(QStringLiteral("port"), 51820);
        const ServerEndpoint endpoint = endpointFromCountryObject(country);
        QVERIFY(endpoint.isValid());
        QCOMPARE(endpoint.host, QStringLiteral("vpn.example.test"));
        QCOMPARE(endpoint.port, 51820);
    }
};

QTEST_MAIN(TestServerEndpoint)
#include "testServerEndpoint.moc"
