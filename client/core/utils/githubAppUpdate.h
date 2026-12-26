#ifndef GITHUBAPPUPDATE_H
#define GITHUBAPPUPDATE_H

#include <QByteArray>
#include <QJsonArray>
#include <QList>
#include <QString>
#include <QUrl>

namespace github_app_update
{
    inline constexpr char kOwner[] = "freeon1989";
    inline constexpr char kRepo[] = "amnezia-client";
    inline constexpr char kReleasesApiUrl[] =
            "https://api.github.com/repos/freeon1989/amnezia-client/releases?per_page=30";
    inline constexpr char kReleasesPageUrl[] = "https://github.com/freeon1989/amnezia-client/releases";

    enum class Platform {
        Windows,
        MacOS,
        Linux,
        Android,
        Other
    };

    struct Asset
    {
        QString name;
        QString downloadUrl;
        qint64 size = 0;
    };

    struct Release
    {
        QString tag;
        QString version;
        QString name;
        QString notes;
        QString pageUrl;
        QString publishedDate;
        bool prerelease = false;
        bool draft = false;
        QList<Asset> assets;
    };

    struct Version
    {
        int major = 0;
        int minor = 0;
        int patch = 0;
        QString suffix;
        bool valid = false;
    };

    Platform currentPlatform();
    Version parseVersion(const QString &text);
    bool isPrereleaseVersion(const QString &text);
    int compareVersions(const QString &left, const QString &right);
    bool isNewerVersion(const QString &candidate, const QString &current);

    bool isAllowedGithubUrl(const QUrl &url);
    QList<Release> parseReleasesJson(const QByteArray &json);
    Asset installerAsset(const Release &release, Platform platform);
    Asset sha256Asset(const Release &release, const QString &installerName);
    bool releaseHasFreeonInstaller(const Release &release, Platform platform);
    Release selectRelease(const QList<Release> &releases, const QString &currentVersion, Platform platform);
    QString parseSha256File(const QByteArray &text, const QString &assetName);
    QString sha256Hex(const QByteArray &data);
    QString sha256HexFile(const QString &path);
}

#endif
