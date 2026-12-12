#include "ruSubnetList.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>

namespace amnezia::ru_bypass
{

    namespace
    {

        bool blockedAddress(quint32 address)
        {
            if (address >= 0xE0000000u)
                return true;

            const auto inside = [](quint32 value, quint32 base, int length) {
                const quint32 mask = 0xFFFFFFFFu << (32 - length);
                return (value & mask) == (base & mask);
            };

            static const quint32 bases[] = { 0x00000000u, 0x0A000000u, 0x64400000u, 0x7F000000u,
                                             0xA9FE0000u, 0xAC100000u, 0xC0000000u, 0xC0000200u,
                                             0xC0A80000u, 0xC6120000u, 0xC6336400u, 0xCB007100u };
            static const int lengths[] = { 8, 8, 10, 8, 16, 12, 24, 24, 16, 15, 24, 24 };
            for (int index = 0; index < 12; ++index) {
                if (inside(address, bases[index], lengths[index]))
                    return true;
            }
            return false;
        }

        QString cachePath(const QString &directory)
        {
            return QDir(directory).filePath(ruSubnetCacheFileName);
        }

        QString preferencesPath(const QString &directory)
        {
            return QDir(directory).filePath(ruSubnetPreferencesFileName);
        }

        qint64 countedAddresses(const QStringList &cidrs)
        {
            qint64 total = 0;
            for (const QString &cidr : cidrs) {
                quint64 count = 0;
                if (!isPublicIpv4Cidr(cidr, &count))
                    return -1;
                total += static_cast<qint64>(count);
            }
            return total;
        }

    }

    QString ruSubnetOriginKey(RuSubnetOrigin origin)
    {
        switch (origin) {
        case RuSubnetOrigin::Cached: return QStringLiteral("cached");
        case RuSubnetOrigin::Updated: return QStringLiteral("updated");
        case RuSubnetOrigin::BuiltIn: return QStringLiteral("builtin");
        }
        return QStringLiteral("builtin");
    }

    QByteArray canonicalRuSubnetText(const QStringList &cidrs)
    {
        QByteArray bytes;
        for (const QString &cidr : cidrs) {
            bytes += cidr.toUtf8();
            bytes += '\n';
        }
        return bytes;
    }

    QString ruSubnetSha256(const QStringList &cidrs)
    {
        return QString::fromLatin1(
                QCryptographicHash::hash(canonicalRuSubnetText(cidrs), QCryptographicHash::Sha256).toHex());
    }

    bool isPublicIpv4Cidr(const QString &cidr, quint64 *ipCount)
    {
        const QString trimmed = cidr.trimmed();
        const int slash = trimmed.indexOf(QLatin1Char('/'));
        if (slash <= 0 || slash != trimmed.lastIndexOf(QLatin1Char('/')))
            return false;

        const QString addressText = trimmed.left(slash);
        const QString prefixText = trimmed.mid(slash + 1);
        if (addressText.isEmpty() || prefixText.isEmpty())
            return false;

        bool ok = false;
        const int prefix = prefixText.toInt(&ok);
        if (!ok || prefix < 1 || prefix > 32 || prefixText != QString::number(prefix))
            return false;

        const QHostAddress address(addressText);
        if (address.protocol() != QAbstractSocket::IPv4Protocol)
            return false;

        quint32 network = address.toIPv4Address();
        const quint32 mask = 0xFFFFFFFFu << (32 - prefix);
        if ((network & mask) != network)
            return false;

        const quint64 size = 1ULL << (32 - prefix);
        const quint32 broadcast = network + static_cast<quint32>(size - 1);
        if (blockedAddress(network) || blockedAddress(broadcast))
            return false;

        if (ipCount)
            *ipCount = size;
        return true;
    }

    RuSubnetDocument parseRuSubnetJson(const QByteArray &bytes)
    {
        RuSubnetDocument document;
        if (bytes.isEmpty())
            return document;

        QJsonParseError error;
        const QJsonDocument json = QJsonDocument::fromJson(bytes, &error);
        if (error.error != QJsonParseError::NoError || !json.isObject())
            return document;

        const QJsonObject object = json.object();
        const QJsonValue cidrValue = object.value(QStringLiteral("cidrs"));
        if (!cidrValue.isArray())
            return document;

        QStringList cidrs;
        const QJsonArray array = cidrValue.toArray();
        cidrs.reserve(array.size());
        qint64 addresses = 0;
        for (const QJsonValue &entry : array) {
            if (!entry.isString())
                return document;
            const QString cidr = entry.toString();
            quint64 count = 0;
            if (!isPublicIpv4Cidr(cidr, &count))
                return document;
            addresses += static_cast<qint64>(count);
            cidrs.append(cidr);
        }

        if (cidrs.size() < ruSubnetMinimumCount)
            return document;

        if (object.contains(QStringLiteral("cidr_count"))
            && object.value(QStringLiteral("cidr_count")).toInt() != cidrs.size())
            return document;

        if (object.contains(QStringLiteral("ip_count"))
            && static_cast<qint64>(object.value(QStringLiteral("ip_count")).toDouble()) != addresses)
            return document;

        const QString expected = object.value(QStringLiteral("sha256")).toString().trimmed().toLower();
        if (!expected.isEmpty() && expected != ruSubnetSha256(cidrs))
            return document;

        document.valid = true;
        document.cidrs = cidrs;
        document.updatedAt = object.value(QStringLiteral("updated_at")).toString();
        document.source = object.value(QStringLiteral("source")).toString();
        document.ipCount = addresses;
        return document;
    }

    RuSubnetDocument parseRuSubnetText(const QString &text, const QString &updatedAt)
    {
        RuSubnetDocument document;
        QStringList cidrs;
        qint64 addresses = 0;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (QString line : lines) {
            line = line.trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')))
                continue;
            quint64 count = 0;
            if (!isPublicIpv4Cidr(line, &count))
                return document;
            addresses += static_cast<qint64>(count);
            cidrs.append(line);
        }

        if (cidrs.size() < ruSubnetMinimumCount)
            return document;

        document.valid = true;
        document.cidrs = cidrs;
        document.updatedAt = updatedAt.isEmpty() ? QDateTime::currentDateTimeUtc().toString(Qt::ISODate) : updatedAt;
        document.source = QStringLiteral("ru-subnets.txt");
        document.ipCount = addresses;
        return document;
    }

    QByteArray ruSubnetDocumentToJson(const RuSubnetDocument &document)
    {
        const qint64 addresses = countedAddresses(document.cidrs);
        QJsonArray cidrs;
        for (const QString &cidr : document.cidrs)
            cidrs.append(cidr);

        QJsonObject object;
        object.insert(QStringLiteral("updated_at"), document.updatedAt);
        object.insert(QStringLiteral("source"), document.source);
        object.insert(QStringLiteral("cidr_count"), document.cidrs.size());
        object.insert(QStringLiteral("ip_count"), addresses < 0 ? 0 : addresses);
        object.insert(QStringLiteral("sha256"), ruSubnetSha256(document.cidrs));
        object.insert(QStringLiteral("cidrs"), cidrs);
        return QJsonDocument(object).toJson(QJsonDocument::Indented);
    }

    RuSubnetSelection selectRuSubnetList(const RuSubnetDocument &downloaded, const RuSubnetDocument &cached,
                                         const QStringList &builtin)
    {
        RuSubnetSelection selection;
        if (downloaded.valid) {
            selection.origin = RuSubnetOrigin::Updated;
            selection.cidrs = downloaded.cidrs;
            selection.updatedAt = downloaded.updatedAt;
            selection.source = downloaded.source;
            return selection;
        }
        if (cached.valid) {
            selection.origin = RuSubnetOrigin::Cached;
            selection.cidrs = cached.cidrs;
            selection.updatedAt = cached.updatedAt;
            selection.source = cached.source;
            return selection;
        }
        selection.origin = RuSubnetOrigin::BuiltIn;
        selection.cidrs = builtin;
        return selection;
    }

    bool saveRuSubnetCache(const QString &directory, const QByteArray &bytes)
    {
        if (directory.isEmpty() || bytes.isEmpty())
            return false;
        if (!QDir().mkpath(directory))
            return false;

        QSaveFile file(cachePath(directory));
        if (!file.open(QIODevice::WriteOnly))
            return false;
        if (file.write(bytes) != bytes.size()) {
            file.cancelWriting();
            return false;
        }
        return file.commit();
    }

    QByteArray readRuSubnetCache(const QString &directory)
    {
        if (directory.isEmpty())
            return {};
        QFile file(cachePath(directory));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return file.readAll();
    }

    bool ruSubnetCacheIsStale(const QString &directory, const QDateTime &now)
    {
        if (directory.isEmpty())
            return true;
        const QFileInfo info(cachePath(directory));
        if (!info.exists())
            return true;
        const QDateTime modified = info.lastModified().toUTC();
        if (!modified.isValid())
            return true;
        return modified.msecsTo(now.toUTC()) >= ruSubnetRefreshIntervalMs;
    }

    bool readRuSubnetAutoUpdate(const QString &directory)
    {
        if (directory.isEmpty() || !QFileInfo::exists(preferencesPath(directory)))
            return true;
        QSettings settings(preferencesPath(directory), QSettings::IniFormat);
        if (!settings.contains(QStringLiteral("autoUpdate")))
            return true;
        return settings.value(QStringLiteral("autoUpdate")).toBool();
    }

    void writeRuSubnetAutoUpdate(const QString &directory, bool enabled)
    {
        if (directory.isEmpty())
            return;
        QDir().mkpath(directory);
        QSettings settings(preferencesPath(directory), QSettings::IniFormat);
        settings.setValue(QStringLiteral("autoUpdate"), enabled);
        settings.sync();
    }

}
