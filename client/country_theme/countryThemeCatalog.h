#ifndef COUNTRYTHEMECATALOG_H
#define COUNTRYTHEMECATALOG_H

#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

namespace amnezia::country_theme
{

    struct CountryThemeEntry
    {
        QString code;
        QString nameRu;
        QString nameEn;
        QString accent;
        QString accent2;
        QString glow;
        QString backgroundUrl;
        QString heroineUrl;
        QString flagUrl;
        QStringList keywords;
        bool gallery = false;
        bool artwork = false;
    };

    class CountryThemeCatalog
    {
    public:
        static const CountryThemeCatalog &instance();

        int themeCount() const;
        int galleryCount() const;
        QStringList themeCodes() const;
        bool isGalleryCode(const QString &code) const;
        bool knowsCountry(const QString &code) const;
        QString detect(const QString &text) const;
        const CountryThemeEntry *find(const QString &code) const;
        const CountryThemeEntry &artworkFor(const QString &countryCode) const;
        QString displayName(const QString &code, bool russian) const;
        QVariantMap toMap(const CountryThemeEntry &entry, bool russian) const;
        QVariantList gallery(const QString &query, bool russian) const;

    private:
        CountryThemeCatalog();

        struct Rule
        {
            QString code;
            QString keyword;
            bool wholeWord = false;
            QRegularExpression pattern;
        };

        QVector<CountryThemeEntry> m_entries;
        QVector<Rule> m_rules;
        int m_defaultIndex = -1;
    };

}

#endif
