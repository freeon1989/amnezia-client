#ifndef RUSUBNETLIST_H
#define RUSUBNETLIST_H

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>

namespace amnezia::ru_bypass
{

    inline constexpr int ruSubnetMinimumCount = 4000;
    inline constexpr qint64 ruSubnetRefreshIntervalMs = 24LL * 60LL * 60LL * 1000LL;
    inline constexpr QLatin1String ruSubnetCacheFileName("ru-subnets.json");
    inline constexpr QLatin1String ruSubnetPreferencesFileName("preferences.ini");

    enum class RuSubnetOrigin {
        BuiltIn,
        Cached,
        Updated
    };

    struct RuSubnetDocument
    {
        bool valid = false;
        QStringList cidrs;
        QString updatedAt;
        QString source;
        qint64 ipCount = 0;
    };

    struct RuSubnetSelection
    {
        RuSubnetOrigin origin = RuSubnetOrigin::BuiltIn;
        QStringList cidrs;
        QString updatedAt;
        QString source;
    };

    QString ruSubnetOriginKey(RuSubnetOrigin origin);
    QByteArray canonicalRuSubnetText(const QStringList &cidrs);
    QString ruSubnetSha256(const QStringList &cidrs);
    bool isPublicIpv4Cidr(const QString &cidr, quint64 *ipCount = nullptr);
    RuSubnetDocument parseRuSubnetJson(const QByteArray &bytes);
    RuSubnetDocument parseRuSubnetText(const QString &text, const QString &updatedAt = QString());
    QByteArray ruSubnetDocumentToJson(const RuSubnetDocument &document);
    RuSubnetSelection selectRuSubnetList(const RuSubnetDocument &downloaded, const RuSubnetDocument &cached,
                                         const QStringList &builtin);
    bool saveRuSubnetCache(const QString &directory, const QByteArray &bytes);
    QByteArray readRuSubnetCache(const QString &directory);
    bool ruSubnetCacheIsStale(const QString &directory, const QDateTime &now = QDateTime::currentDateTimeUtc());
    bool readRuSubnetAutoUpdate(const QString &directory);
    void writeRuSubnetAutoUpdate(const QString &directory, bool enabled);

}

#endif
