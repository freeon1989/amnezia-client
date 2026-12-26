#ifndef COUNTRYTHEMECONTROLLER_H
#define COUNTRYTHEMECONTROLLER_H

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class QNetworkAccessManager;

namespace amnezia::country_theme
{

    inline constexpr QLatin1String countryThemeModeKey("Conf/countryThemeMode");
    inline constexpr QLatin1String countryThemePinnedKey("Conf/countryThemePinnedCode");

    class CountryThemeExitLookup;

    class CountryThemeController : public QObject
    {
        Q_OBJECT

        Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
        Q_PROPERTY(QString pinnedCode READ pinnedCode NOTIFY pinChanged)
        Q_PROPERTY(bool pinned READ isPinned NOTIFY pinChanged)
        Q_PROPERTY(bool showArtwork READ showArtwork NOTIFY modeChanged)
        Q_PROPERTY(bool showHeroine READ showHeroine NOTIFY modeChanged)
        Q_PROPERTY(bool showBadge READ showBadge NOTIFY modeChanged)
        Q_PROPERTY(bool useRussianNames READ useRussianNames WRITE setUseRussianNames NOTIFY themeChanged)
        Q_PROPERTY(QString themeCode READ themeCode NOTIFY themeChanged)
        Q_PROPERTY(QString countryCode READ countryCode NOTIFY themeChanged)
        Q_PROPERTY(QString countryName READ countryName NOTIFY themeChanged)
        Q_PROPERTY(QString badgeDetail READ badgeDetail NOTIFY themeChanged)
        Q_PROPERTY(QString accent READ accent NOTIFY themeChanged)
        Q_PROPERTY(QString accent2 READ accent2 NOTIFY themeChanged)
        Q_PROPERTY(QString glow READ glow NOTIFY themeChanged)
        Q_PROPERTY(QString backgroundUrl READ backgroundUrl NOTIFY themeChanged)
        Q_PROPERTY(QString heroineUrl READ heroineUrl NOTIFY themeChanged)
        Q_PROPERTY(QString flagUrl READ flagUrl NOTIFY themeChanged)

    public:
        using ReadValue = std::function<QVariant(const QString &key, const QVariant &fallback)>;
        using WriteValue = std::function<void(const QString &key, const QVariant &value)>;

        explicit CountryThemeController(ReadValue read, WriteValue write, QNetworkAccessManager *network,
                                        QObject *parent = nullptr);

        QString mode() const;
        void setMode(const QString &mode);
        QString pinnedCode() const;
        bool isPinned() const;
        bool showArtwork() const;
        bool showHeroine() const;
        bool showBadge() const;
        bool useRussianNames() const;
        void setUseRussianNames(bool russian);
        QString themeCode() const;
        QString countryCode() const;
        QString countryName() const;
        QString badgeDetail() const;
        QString accent() const;
        QString accent2() const;
        QString glow() const;
        QString backgroundUrl() const;
        QString heroineUrl() const;
        QString flagUrl() const;

        void noteExit(const QString &countryCode, const QString &city, const QString &ip);

    public slots:
        void noteServer(const QString &name, const QString &description);
        void noteServerCountry(const QString &countryCode);
        void setVpnConnected(bool connected);
        void pinCountry(const QString &code);
        void clearPin();
        QVariantList gallery(const QString &query) const;
        QVariantMap themeByCode(const QString &code) const;

    signals:
        void modeChanged();
        void pinChanged();
        void themeChanged();

    private:
        QString normalizeMode(const QString &mode) const;
        void recompute();
        QString currentBadgeDetail() const;

        ReadValue m_read;
        WriteValue m_write;
        CountryThemeExitLookup *m_lookup = nullptr;
        QString m_mode = QStringLiteral("full");
        QString m_pinned;
        QString m_serverText;
        QString m_serverCountry;
        bool m_vpnConnected = false;
        bool m_russian = false;
        QString m_exitCountry;
        QString m_exitCity;
        QString m_exitIp;
        QString m_themeCode;
        QString m_countryCode;
        QString m_accent;
        QString m_accent2;
        QString m_glow;
        QString m_backgroundUrl;
        QString m_heroineUrl;
        QString m_flagUrl;
        QString m_badgeDetail;
    };

}

#endif
