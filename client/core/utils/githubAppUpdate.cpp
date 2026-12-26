#include "githubAppUpdate.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace github_app_update
{
    namespace
    {
        const QRegularExpression kVersionPattern(QStringLiteral("^v?(\\d+)\\.(\\d+)\\.(\\d+)(?:-([0-9A-Za-z.-]+))?$"));
        const QRegularExpression kSha256Pattern(QStringLiteral("\\b([0-9a-fA-F]{64})\\b"));

        bool isSha256Name(const QString &name)
        {
            return name.endsWith(QLatin1String(".sha256"));
        }

        bool isFreeonAsset(const QString &name)
        {
            return name.startsWith(QLatin1String("FreeonVPN_")) && !isSha256Name(name);
        }

        bool matchesInstaller(const QString &name, Platform platform)
        {
            if (!isFreeonAsset(name)) {
                return false;
            }

            switch (platform) {
            case Platform::Windows: return name.endsWith(QLatin1String("_windows_x64.exe"));
            case Platform::MacOS: return name.endsWith(QLatin1String("_macos_x64.pkg"));
            case Platform::Linux: return name.endsWith(QLatin1String("_linux_x64.run"));
            case Platform::Android: return name.endsWith(QLatin1String(".apk"));
            case Platform::Other: return false;
            }
            return false;
        }

        int compareSuffix(const QString &left, const QString &right)
        {
            if (left == right) {
                return 0;
            }
            if (left.isEmpty()) {
                return 1;
            }
            if (right.isEmpty()) {
                return -1;
            }

            const QStringList leftParts = left.split(QLatin1Char('.'), Qt::SkipEmptyParts);
            const QStringList rightParts = right.split(QLatin1Char('.'), Qt::SkipEmptyParts);
            const int count = qMax(leftParts.size(), rightParts.size());
            for (int i = 0; i < count; ++i) {
                const QString leftPart = i < leftParts.size() ? leftParts.at(i) : QString();
                const QString rightPart = i < rightParts.size() ? rightParts.at(i) : QString();
                bool leftOk = false;
                bool rightOk = false;
                const int leftNumber = leftPart.toInt(&leftOk);
                const int rightNumber = rightPart.toInt(&rightOk);
                if (leftOk && rightOk) {
                    if (leftNumber != rightNumber) {
                        return leftNumber < rightNumber ? -1 : 1;
                    }
                    continue;
                }

                static const QRegularExpression trailingNumber(QStringLiteral("^(.*?)(\\d+)$"));
                const QRegularExpressionMatch leftMatch = trailingNumber.match(leftPart);
                const QRegularExpressionMatch rightMatch = trailingNumber.match(rightPart);
                if (leftMatch.hasMatch() && rightMatch.hasMatch() && leftMatch.captured(1) == rightMatch.captured(1)) {
                    const int leftTail = leftMatch.captured(2).toInt();
                    const int rightTail = rightMatch.captured(2).toInt();
                    if (leftTail != rightTail) {
                        return leftTail < rightTail ? -1 : 1;
                    }
                    continue;
                }

                const int textCompare = QString::compare(leftPart, rightPart, Qt::CaseInsensitive);
                if (textCompare != 0) {
                    return textCompare < 0 ? -1 : 1;
                }
            }
            return 0;
        }

        Asset assetFromJson(const QJsonObject &object)
        {
            Asset asset;
            asset.name = object.value(QStringLiteral("name")).toString();
            asset.downloadUrl = object.value(QStringLiteral("browser_download_url")).toString();
            asset.size = static_cast<qint64>(object.value(QStringLiteral("size")).toDouble());
            return asset;
        }

        Release releaseFromJson(const QJsonObject &object)
        {
            Release release;
            release.tag = object.value(QStringLiteral("tag_name")).toString();
            const Version parsed = parseVersion(release.tag);
            release.version = parsed.valid
                    ? QStringLiteral("%1.%2.%3").arg(parsed.major).arg(parsed.minor).arg(parsed.patch)
                    : QString();
            if (parsed.valid && !parsed.suffix.isEmpty()) {
                release.version += QLatin1Char('-') + parsed.suffix;
            }
            release.name = object.value(QStringLiteral("name")).toString();
            release.notes = object.value(QStringLiteral("body")).toString();
            release.pageUrl = object.value(QStringLiteral("html_url")).toString();
            const QString published = object.value(QStringLiteral("published_at")).toString();
            release.publishedDate = published.left(10);
            release.prerelease =
                    object.value(QStringLiteral("prerelease")).toBool() || isPrereleaseVersion(release.version);
            release.draft = object.value(QStringLiteral("draft")).toBool();

            const QJsonArray assets = object.value(QStringLiteral("assets")).toArray();
            for (const QJsonValue &value : assets) {
                if (!value.isObject()) {
                    continue;
                }
                const Asset asset = assetFromJson(value.toObject());
                if (!asset.name.isEmpty() && isAllowedGithubUrl(QUrl(asset.downloadUrl))) {
                    release.assets.append(asset);
                }
            }

            if (!isAllowedGithubUrl(QUrl(release.pageUrl))) {
                release.pageUrl = QStringLiteral("%1/tag/%2").arg(QLatin1String(kReleasesPageUrl), release.tag);
            }
            return release;
        }
    }

    Platform currentPlatform()
    {
#if defined(Q_OS_ANDROID)
        return Platform::Android;
#elif defined(Q_OS_WINDOWS)
        return Platform::Windows;
#elif defined(Q_OS_MACOS)
        return Platform::MacOS;
#elif defined(Q_OS_LINUX)
        return Platform::Linux;
#else
        return Platform::Other;
#endif
    }

    Version parseVersion(const QString &text)
    {
        Version version;
        const QRegularExpressionMatch match = kVersionPattern.match(text.trimmed());
        if (!match.hasMatch()) {
            return version;
        }
        version.major = match.captured(1).toInt();
        version.minor = match.captured(2).toInt();
        version.patch = match.captured(3).toInt();
        version.suffix = match.captured(4);
        version.valid = true;
        return version;
    }

    bool isPrereleaseVersion(const QString &text)
    {
        const Version version = parseVersion(text);
        return version.valid && !version.suffix.isEmpty();
    }

    int compareVersions(const QString &left, const QString &right)
    {
        const Version leftVersion = parseVersion(left);
        const Version rightVersion = parseVersion(right);
        if (!leftVersion.valid || !rightVersion.valid) {
            return 0;
        }
        if (leftVersion.major != rightVersion.major) {
            return leftVersion.major < rightVersion.major ? -1 : 1;
        }
        if (leftVersion.minor != rightVersion.minor) {
            return leftVersion.minor < rightVersion.minor ? -1 : 1;
        }
        if (leftVersion.patch != rightVersion.patch) {
            return leftVersion.patch < rightVersion.patch ? -1 : 1;
        }
        return compareSuffix(leftVersion.suffix, rightVersion.suffix);
    }

    bool isNewerVersion(const QString &candidate, const QString &current)
    {
        return parseVersion(candidate).valid && parseVersion(current).valid && compareVersions(candidate, current) > 0;
    }

    bool isAllowedGithubUrl(const QUrl &url)
    {
        if (!url.isValid() || url.scheme() != QLatin1String("https") || !url.userName().isEmpty()
            || url.port(443) != 443) {
            return false;
        }
        const QString host = url.host().toLower();
        return host == QLatin1String("api.github.com") || host == QLatin1String("github.com")
                || host == QLatin1String("objects.githubusercontent.com")
                || host == QLatin1String("release-assets.githubusercontent.com")
                || host == QLatin1String("github-releases.githubusercontent.com");
    }

    QList<Release> parseReleasesJson(const QByteArray &json)
    {
        QList<Release> releases;
        const QJsonDocument document = QJsonDocument::fromJson(json);
        if (document.isArray()) {
            const QJsonArray array = document.array();
            for (const QJsonValue &value : array) {
                if (value.isObject()) {
                    releases.append(releaseFromJson(value.toObject()));
                }
            }
        } else if (document.isObject()) {
            releases.append(releaseFromJson(document.object()));
        }
        return releases;
    }

    Asset installerAsset(const Release &release, Platform platform)
    {
        Asset preferred;
        for (const Asset &asset : release.assets) {
            if (!matchesInstaller(asset.name, platform)) {
                continue;
            }
            if (platform == Platform::Android && asset.name.contains(QLatin1String("arm64-v8a"))) {
                return asset;
            }
            if (preferred.name.isEmpty()) {
                preferred = asset;
            }
        }
        return preferred;
    }

    Asset sha256Asset(const Release &release, const QString &installerName)
    {
        const QString shaName = installerName + QLatin1String(".sha256");
        for (const Asset &asset : release.assets) {
            if (asset.name == shaName) {
                return asset;
            }
        }
        return {};
    }

    bool releaseHasFreeonInstaller(const Release &release, Platform platform)
    {
        if (platform == Platform::Other) {
            for (const Asset &asset : release.assets) {
                if (isFreeonAsset(asset.name)) {
                    return true;
                }
            }
            return false;
        }
        return !installerAsset(release, platform).name.isEmpty();
    }

    Release selectRelease(const QList<Release> &releases, const QString &currentVersion, Platform platform)
    {
        const bool currentIsPrerelease = isPrereleaseVersion(currentVersion);
        Release selected;
        for (const Release &release : releases) {
            if (release.draft || release.version.isEmpty()) {
                continue;
            }
            if (release.prerelease && !currentIsPrerelease) {
                continue;
            }
            if (!releaseHasFreeonInstaller(release, platform)) {
                continue;
            }
            if (selected.version.isEmpty() || compareVersions(release.version, selected.version) > 0) {
                selected = release;
            }
        }

        if (selected.version.isEmpty() || !isNewerVersion(selected.version, currentVersion)) {
            return {};
        }
        return selected;
    }

    QString parseSha256File(const QByteArray &text, const QString &assetName)
    {
        const QString content = QString::fromUtf8(text);
        const QStringList lines = content.split(QRegularExpression(QStringLiteral("[\\r\\n]+")), Qt::SkipEmptyParts);
        for (const QString &rawLine : lines) {
            const QString line = rawLine.trimmed();
            const QRegularExpressionMatch match = kSha256Pattern.match(line);
            if (match.hasMatch() && (assetName.isEmpty() || line.contains(assetName))) {
                return match.captured(1).toLower();
            }
        }
        if (lines.size() == 1) {
            const QString line = lines.first().trimmed();
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            const QRegularExpressionMatch match = kSha256Pattern.match(line);
            if (match.hasMatch() && parts.size() == 1) {
                return match.captured(1).toLower();
            }
        }
        return {};
    }

    QString sha256Hex(const QByteArray &data)
    {
        return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
    }

    QString sha256HexFile(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }

        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&file)) {
            return {};
        }
        return QString::fromLatin1(hash.result().toHex());
    }
}
