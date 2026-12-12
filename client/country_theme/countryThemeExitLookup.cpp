#include "countryThemeExitLookup.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace amnezia::country_theme
{

    namespace
    {

        constexpr int kTimeoutMs = 5000;

        CountryThemeExitGeo parseGeoObject(const QJsonObject &object, bool requireSuccess)
        {
            CountryThemeExitGeo geo;
            if (requireSuccess && !object.value(QStringLiteral("success")).toBool())
                return geo;
            geo.countryCode = normalizeCountryCode(object.value(QStringLiteral("country_code")).toString());
            geo.city = object.value(QStringLiteral("city")).toString().trimmed();
            geo.ip = object.value(QStringLiteral("ip")).toString().trimmed();
            geo.ok = !geo.countryCode.isEmpty();
            return geo;
        }

    }

    QString normalizeCountryCode(const QString &value)
    {
        const QString code = value.trimmed().toLower();
        if (code.size() != 2)
            return {};
        for (const QChar character : code) {
            if (character < QLatin1Char('a') || character > QLatin1Char('z'))
                return {};
        }
        return code;
    }

    CountryThemeExitGeo parseIpWhoBody(const QByteArray &body)
    {
        return parseGeoObject(QJsonDocument::fromJson(body).object(), true);
    }

    CountryThemeExitGeo parseGeoJsBody(const QByteArray &body)
    {
        return parseGeoObject(QJsonDocument::fromJson(body).object(), false);
    }

    bool exitLookupCacheFresh(const QDateTime &cachedAt, const QDateTime &now, qint64 cacheMs)
    {
        if (!cachedAt.isValid() || !now.isValid() || cacheMs <= 0)
            return false;
        const qint64 elapsed = cachedAt.msecsTo(now);
        return elapsed >= 0 && elapsed < cacheMs;
    }

    CountryThemeExitLookup::CountryThemeExitLookup(QNetworkAccessManager *network, QObject *parent)
        : QObject(parent), m_network(network)
    {
    }

    void CountryThemeExitLookup::request(bool force)
    {
        if (!m_network)
            return;
        if (!force && exitLookupCacheFresh(m_cachedAt, QDateTime::currentDateTimeUtc()) && m_cached.ok) {
            emit resolved(m_cached.countryCode, m_cached.city, m_cached.ip);
            return;
        }
        if (m_reply && !force)
            return;
        begin(Host::IpWho);
    }

    void CountryThemeExitLookup::cancel()
    {
        ++m_generation;
        if (!m_reply)
            return;
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }

    void CountryThemeExitLookup::begin(Host host)
    {
        if (m_reply) {
            m_reply->abort();
            m_reply->deleteLater();
            m_reply = nullptr;
        }
        ++m_generation;
        const int generation = m_generation;
        const QUrl url(host == Host::IpWho ? QStringLiteral("https://ipwho.is/")
                                           : QStringLiteral("https://get.geojs.io/v1/ip/geo.json"));
        QNetworkRequest request(url);
        request.setTransferTimeout(kTimeoutMs);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("AmneziaVPN"));
        m_reply = m_network->get(request);
        connect(m_reply, &QNetworkReply::finished, this, [this, generation, host]() { finish(generation, host); });
    }

    void CountryThemeExitLookup::finish(int generation, Host host)
    {
        if (!m_reply || generation != m_generation)
            return;
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        const bool failed = reply->error() != QNetworkReply::NoError;
        const QByteArray body = failed ? QByteArray() : reply->readAll();
        reply->deleteLater();
        const CountryThemeExitGeo geo =
                failed ? CountryThemeExitGeo() : (host == Host::IpWho ? parseIpWhoBody(body) : parseGeoJsBody(body));
        if (!geo.ok) {
            if (host == Host::IpWho)
                begin(Host::GeoJs);
            return;
        }
        m_cached = geo;
        m_cachedAt = QDateTime::currentDateTimeUtc();
        emit resolved(geo.countryCode, geo.city, geo.ip);
    }

}
