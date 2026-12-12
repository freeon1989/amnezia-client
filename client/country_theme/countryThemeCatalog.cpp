#include "countryThemeCatalog.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace amnezia::country_theme
{

    namespace
    {

        CountryThemeEntry readEntry(const QJsonObject &object, bool artwork)
        {
            CountryThemeEntry entry;
            entry.code = object.value(QStringLiteral("code")).toString();
            entry.nameRu = object.value(QStringLiteral("nameRu")).toString();
            entry.nameEn = object.value(QStringLiteral("nameEn")).toString();
            entry.accent = object.value(QStringLiteral("accent")).toString();
            entry.accent2 = object.value(QStringLiteral("accent2")).toString();
            entry.glow = object.value(QStringLiteral("glow")).toString();
            entry.backgroundUrl = object.value(QStringLiteral("background")).toString();
            entry.heroineUrl = object.value(QStringLiteral("heroine")).toString();
            entry.flagUrl = object.value(QStringLiteral("flag")).toString();
            entry.gallery = object.value(QStringLiteral("gallery")).toBool();
            entry.artwork = artwork;
            const QJsonArray keywords = object.value(QStringLiteral("keywords")).toArray();
            for (const QJsonValue &keyword : keywords)
                entry.keywords.append(keyword.toString().trimmed().toLower());
            return entry;
        }

    }

    const CountryThemeCatalog &CountryThemeCatalog::instance()
    {
        static const CountryThemeCatalog catalog;
        return catalog;
    }

    CountryThemeCatalog::CountryThemeCatalog()
    {
        QFile file(QStringLiteral(":/country_theme/catalog/themes.json"));
        if (!file.open(QIODevice::ReadOnly))
            return;

        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        const auto appendRules = [this](const CountryThemeEntry &entry) {
            for (const QString &keyword : entry.keywords) {
                if (keyword.isEmpty())
                    continue;
                Rule rule;
                rule.code = entry.code;
                rule.keyword = keyword;
                rule.wholeWord = keyword.size() <= 4;
                if (rule.wholeWord) {
                    rule.pattern = QRegularExpression(QStringLiteral("(?<!\\w)") + QRegularExpression::escape(keyword)
                                                              + QStringLiteral("(?!\\w)"),
                                                      QRegularExpression::UseUnicodePropertiesOption);
                }
                m_rules.append(rule);
            }
        };

        const QJsonArray themes = root.value(QStringLiteral("themes")).toArray();
        for (const QJsonValue &value : themes) {
            CountryThemeEntry entry = readEntry(value.toObject(), true);
            if (entry.code.isEmpty())
                continue;
            if (entry.code == QLatin1String("default"))
                m_defaultIndex = m_entries.size();
            m_entries.append(entry);
            appendRules(m_entries.constLast());
        }

        const QJsonArray flagOnly = root.value(QStringLiteral("flagOnly")).toArray();
        for (const QJsonValue &value : flagOnly) {
            CountryThemeEntry entry = readEntry(value.toObject(), false);
            if (entry.code.isEmpty())
                continue;
            entry.gallery = false;
            entry.artwork = false;
            m_entries.append(entry);
            appendRules(m_entries.constLast());
        }
    }

    int CountryThemeCatalog::themeCount() const
    {
        int count = 0;
        for (const CountryThemeEntry &entry : m_entries) {
            if (entry.artwork)
                ++count;
        }
        return count;
    }

    int CountryThemeCatalog::galleryCount() const
    {
        int count = 0;
        for (const CountryThemeEntry &entry : m_entries) {
            if (entry.gallery)
                ++count;
        }
        return count;
    }

    QStringList CountryThemeCatalog::themeCodes() const
    {
        QStringList codes;
        for (const CountryThemeEntry &entry : m_entries) {
            if (entry.artwork)
                codes.append(entry.code);
        }
        return codes;
    }

    bool CountryThemeCatalog::isGalleryCode(const QString &code) const
    {
        const CountryThemeEntry *entry = find(code);
        return entry && entry->gallery;
    }

    bool CountryThemeCatalog::knowsCountry(const QString &code) const
    {
        const CountryThemeEntry *entry = find(code);
        return entry && entry->code != QLatin1String("default");
    }

    QString CountryThemeCatalog::detect(const QString &text) const
    {
        const QString folded = text.toLower();
        for (const Rule &rule : m_rules) {
            if (rule.wholeWord) {
                if (rule.pattern.isValid() && rule.pattern.match(folded).hasMatch())
                    return rule.code;
            } else if (folded.contains(rule.keyword)) {
                return rule.code;
            }
        }
        return {};
    }

    const CountryThemeEntry *CountryThemeCatalog::find(const QString &code) const
    {
        for (const CountryThemeEntry &entry : m_entries) {
            if (entry.code == code)
                return &entry;
        }
        return nullptr;
    }

    const CountryThemeEntry &CountryThemeCatalog::artworkFor(const QString &countryCode) const
    {
        static const CountryThemeEntry kEmpty;
        const CountryThemeEntry *entry = find(countryCode);
        if (entry && entry->artwork)
            return *entry;
        if (m_defaultIndex >= 0 && m_defaultIndex < m_entries.size())
            return m_entries.at(m_defaultIndex);
        if (!m_entries.isEmpty())
            return m_entries.at(0);
        return kEmpty;
    }

    QString CountryThemeCatalog::displayName(const QString &code, bool russian) const
    {
        const CountryThemeEntry *entry = find(code);
        if (!entry)
            entry = m_defaultIndex >= 0 ? &m_entries.at(m_defaultIndex) : nullptr;
        if (!entry)
            return QStringLiteral("Amnezia");
        return russian ? entry->nameRu : entry->nameEn;
    }

    QVariantMap CountryThemeCatalog::toMap(const CountryThemeEntry &entry, bool russian) const
    {
        const CountryThemeEntry &artwork = entry.artwork ? entry : artworkFor(entry.code);
        QVariantMap map;
        map.insert(QStringLiteral("code"), entry.code);
        map.insert(QStringLiteral("name"), russian ? entry.nameRu : entry.nameEn);
        map.insert(QStringLiteral("nameRu"), entry.nameRu);
        map.insert(QStringLiteral("nameEn"), entry.nameEn);
        map.insert(QStringLiteral("accent"), artwork.accent);
        map.insert(QStringLiteral("accent2"), artwork.accent2);
        map.insert(QStringLiteral("glow"), artwork.glow);
        map.insert(QStringLiteral("background"), entry.artwork ? entry.backgroundUrl : artwork.backgroundUrl);
        map.insert(QStringLiteral("heroine"), entry.artwork ? entry.heroineUrl : artwork.heroineUrl);
        map.insert(QStringLiteral("flag"), entry.flagUrl);
        return map;
    }

    QVariantList CountryThemeCatalog::gallery(const QString &query, bool russian) const
    {
        const QString needle = query.trimmed().toLower();
        QVariantList rows;
        for (const CountryThemeEntry &entry : m_entries) {
            if (!entry.gallery)
                continue;
            const bool asciiCode = needle.size() <= 2 && !needle.isEmpty()
                    && std::all_of(needle.cbegin(), needle.cend(),
                                   [](QChar character) { return character.unicode() < 128 && character.isLetter(); });
            const bool matched = needle.isEmpty() || entry.code == needle
                    || (!asciiCode
                        && (entry.nameEn.toLower().contains(needle) || entry.nameRu.toLower().contains(needle)));
            if (!matched)
                continue;
            rows.append(toMap(entry, russian));
        }
        std::sort(rows.begin(), rows.end(), [](const QVariant &left, const QVariant &right) {
            return left.toMap()
                           .value(QStringLiteral("name"))
                           .toString()
                           .localeAwareCompare(right.toMap().value(QStringLiteral("name")).toString())
                    < 0;
        });
        return rows;
    }

}
