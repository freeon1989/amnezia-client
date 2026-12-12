#ifndef COUNTRYTHEMEEXITLOOKUP_H
#define COUNTRYTHEMEEXITLOOKUP_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

namespace amnezia::country_theme
{

    struct CountryThemeExitGeo
    {
        QString countryCode;
        QString city;
        QString ip;
        bool ok = false;
    };

    QString normalizeCountryCode(const QString &value);
    CountryThemeExitGeo parseIpWhoBody(const QByteArray &body);
    CountryThemeExitGeo parseGeoJsBody(const QByteArray &body);
    bool exitLookupCacheFresh(const QDateTime &cachedAt, const QDateTime &now, qint64 cacheMs = 90000);

    class CountryThemeExitLookup : public QObject
    {
        Q_OBJECT

    public:
        explicit CountryThemeExitLookup(QNetworkAccessManager *network, QObject *parent = nullptr);

        void request(bool force);
        void cancel();

    signals:
        void resolved(const QString &countryCode, const QString &city, const QString &ip);

    private:
        enum class Host {
            IpWho,
            GeoJs
        };

        void begin(Host host);
        void finish(int generation, Host host);

        QNetworkAccessManager *m_network = nullptr;
        QNetworkReply *m_reply = nullptr;
        int m_generation = 0;
        CountryThemeExitGeo m_cached;
        QDateTime m_cachedAt;
    };

}

#endif
