#include "countryThemeController.h"

#include "countryThemeCatalog.h"
#include "countryThemeExitLookup.h"

#include <QNetworkAccessManager>

namespace amnezia::country_theme
{

    CountryThemeController::CountryThemeController(ReadValue read, WriteValue write, QNetworkAccessManager *network,
                                                   QObject *parent)
        : QObject(parent), m_read(std::move(read)), m_write(std::move(write))
    {
        if (m_read)
            m_mode = normalizeMode(m_read(countryThemeModeKey, QStringLiteral("full")).toString());
        if (m_read) {
            const QString pinned = m_read(countryThemePinnedKey, QString()).toString().trimmed().toLower();
            if (CountryThemeCatalog::instance().isGalleryCode(pinned))
                m_pinned = pinned;
        }
        m_lookup = new CountryThemeExitLookup(network, this);
        connect(m_lookup, &CountryThemeExitLookup::resolved, this,
                [this](const QString &countryCode, const QString &city, const QString &ip) {
                    noteExit(countryCode, city, ip);
                });
        recompute();
    }

    QString CountryThemeController::mode() const
    {
        return m_mode;
    }

    void CountryThemeController::setMode(const QString &mode)
    {
        const QString normalized = normalizeMode(mode);
        if (m_mode == normalized)
            return;
        m_mode = normalized;
        if (m_write)
            m_write(countryThemeModeKey, m_mode);
        emit modeChanged();
    }

    QString CountryThemeController::pinnedCode() const
    {
        return m_pinned;
    }

    bool CountryThemeController::isPinned() const
    {
        return !m_pinned.isEmpty();
    }

    bool CountryThemeController::showArtwork() const
    {
        return m_mode != QLatin1String("classic");
    }

    bool CountryThemeController::showHeroine() const
    {
        return m_mode == QLatin1String("full");
    }

    bool CountryThemeController::showBadge() const
    {
        return m_mode != QLatin1String("classic");
    }

    bool CountryThemeController::useRussianNames() const
    {
        return m_russian;
    }

    void CountryThemeController::setUseRussianNames(bool russian)
    {
        if (m_russian == russian)
            return;
        m_russian = russian;
        emit themeChanged();
    }

    QString CountryThemeController::themeCode() const
    {
        return m_themeCode;
    }

    QString CountryThemeController::countryCode() const
    {
        return m_countryCode;
    }

    QString CountryThemeController::countryName() const
    {
        const QString code = m_countryCode.isEmpty() ? QStringLiteral("default") : m_countryCode;
        return CountryThemeCatalog::instance().displayName(code, m_russian);
    }

    QString CountryThemeController::badgeDetail() const
    {
        return m_badgeDetail;
    }

    QString CountryThemeController::accent() const
    {
        return m_accent;
    }

    QString CountryThemeController::accent2() const
    {
        return m_accent2;
    }

    QString CountryThemeController::glow() const
    {
        return m_glow;
    }

    QString CountryThemeController::backgroundUrl() const
    {
        return m_backgroundUrl;
    }

    QString CountryThemeController::heroineUrl() const
    {
        return m_heroineUrl;
    }

    QString CountryThemeController::flagUrl() const
    {
        return m_flagUrl;
    }

    void CountryThemeController::noteExit(const QString &countryCode, const QString &city, const QString &ip)
    {
        if (!m_vpnConnected)
            return;
        m_exitCountry = normalizeCountryCode(countryCode);
        m_exitCity = city.trimmed();
        m_exitIp = ip.trimmed();
        recompute();
    }

    void CountryThemeController::noteServer(const QString &name, const QString &description)
    {
        const QString text = name + QLatin1Char('\n') + description;
        if (text == m_serverText)
            return;
        m_serverText = text;
        recompute();
        if (m_vpnConnected)
            m_lookup->request(true);
    }

    void CountryThemeController::noteServerCountry(const QString &countryCode)
    {
        QString normalized = countryCode.trimmed().toLower();
        const int separator = normalized.indexOf(QLatin1Char('-'));
        if (separator > 0)
            normalized = normalized.left(separator);
        if (normalized == m_serverCountry)
            return;
        m_serverCountry = normalized;
        recompute();
    }

    void CountryThemeController::setVpnConnected(bool connected)
    {
        if (m_vpnConnected == connected)
            return;
        m_vpnConnected = connected;
        if (!connected) {
            m_exitCountry.clear();
            m_exitCity.clear();
            m_exitIp.clear();
            m_lookup->cancel();
        }
        recompute();
        if (connected)
            m_lookup->request(false);
    }

    void CountryThemeController::pinCountry(const QString &code)
    {
        const QString normalized = code.trimmed().toLower();
        if (!CountryThemeCatalog::instance().isGalleryCode(normalized) || m_pinned == normalized)
            return;
        m_pinned = normalized;
        if (m_write)
            m_write(countryThemePinnedKey, m_pinned);
        emit pinChanged();
        recompute();
    }

    void CountryThemeController::clearPin()
    {
        if (m_pinned.isEmpty())
            return;
        m_pinned.clear();
        if (m_write)
            m_write(countryThemePinnedKey, QString());
        emit pinChanged();
        recompute();
    }

    QVariantList CountryThemeController::gallery(const QString &query) const
    {
        return CountryThemeCatalog::instance().gallery(query, m_russian);
    }

    QVariantMap CountryThemeController::themeByCode(const QString &code) const
    {
        const CountryThemeEntry *entry = CountryThemeCatalog::instance().find(code.trimmed().toLower());
        if (!entry || !entry->gallery)
            return {};
        return CountryThemeCatalog::instance().toMap(*entry, m_russian);
    }

    QString CountryThemeController::normalizeMode(const QString &mode) const
    {
        const QString value = mode.trimmed().toLower();
        if (value == QLatin1String("full") || value == QLatin1String("minimal") || value == QLatin1String("classic"))
            return value;
        return QStringLiteral("full");
    }

    void CountryThemeController::recompute()
    {
        const CountryThemeCatalog &catalog = CountryThemeCatalog::instance();
        QString countryCode;
        if (catalog.isGalleryCode(m_pinned))
            countryCode = m_pinned;
        else if (m_vpnConnected && catalog.knowsCountry(m_exitCountry))
            countryCode = m_exitCountry;
        else if (catalog.knowsCountry(m_serverCountry))
            countryCode = m_serverCountry;
        else
            countryCode = catalog.detect(m_serverText);

        const CountryThemeEntry *country = catalog.find(countryCode);
        const CountryThemeEntry &artwork = catalog.artworkFor(countryCode);
        const QString flagUrl = country && !country->flagUrl.isEmpty() ? country->flagUrl : QString();
        const QString detail = currentBadgeDetail();
        const bool changed = countryCode != m_countryCode || artwork.code != m_themeCode || flagUrl != m_flagUrl
                || artwork.backgroundUrl != m_backgroundUrl || artwork.heroineUrl != m_heroineUrl
                || artwork.accent != m_accent || artwork.accent2 != m_accent2 || artwork.glow != m_glow
                || detail != m_badgeDetail;
        m_countryCode = countryCode;
        m_themeCode = artwork.code;
        m_accent = artwork.accent;
        m_accent2 = artwork.accent2;
        m_glow = artwork.glow;
        m_backgroundUrl = artwork.backgroundUrl;
        m_heroineUrl = artwork.heroineUrl;
        m_flagUrl = flagUrl;
        m_badgeDetail = detail;
        if (changed)
            emit themeChanged();
    }

    QString CountryThemeController::currentBadgeDetail() const
    {
        if (!m_vpnConnected || !m_pinned.isEmpty() || m_exitIp.isEmpty())
            return {};
        if (m_exitCity.isEmpty())
            return m_exitIp;
        return m_exitCity + QStringLiteral(" · ") + m_exitIp;
    }

}
