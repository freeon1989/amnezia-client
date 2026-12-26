#include "core/utils/githubAppUpdate.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace github_app_update;

namespace
{
    QByteArray sampleReleasesJson()
    {
        QFile file(QStringLiteral(GITHUB_APP_UPDATE_SAMPLE_JSON));
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        return file.readAll();
    }
}

class TestGithubAppUpdate : public QObject
{
    Q_OBJECT

private slots:
    void parsesFreeonTagsAndRejectsInstallerFilenameVersion()
    {
        QVERIFY(parseVersion(QStringLiteral("v1.0.5")).valid);
        QCOMPARE(parseVersion(QStringLiteral("v1.0.5")).major, 1);
        QCOMPARE(parseVersion(QStringLiteral("1.0.5")).patch, 5);
        QVERIFY(parseVersion(QStringLiteral("v1.0.4-rc2")).valid);
        QCOMPARE(parseVersion(QStringLiteral("v1.0.4-rc2")).suffix, QStringLiteral("rc2"));
        QVERIFY(!parseVersion(QStringLiteral("5.1.1.11")).valid);
        QVERIFY(!isNewerVersion(QStringLiteral("5.1.1.11"), QStringLiteral("1.0.5")));
        QVERIFY(!isNewerVersion(QStringLiteral("1.0.5"), QStringLiteral("5.1.1.11")));
    }

    void comparesReleaseTagsWithoutUsingFilenameVersions()
    {
        QVERIFY(isNewerVersion(QStringLiteral("v1.0.6"), QStringLiteral("1.0.5")));
        QVERIFY(!isNewerVersion(QStringLiteral("v1.0.5"), QStringLiteral("1.0.5")));
        QVERIFY(!isNewerVersion(QStringLiteral("1.0.5"), QStringLiteral("1.0.5")));
        QVERIFY(compareVersions(QStringLiteral("1.0.4"), QStringLiteral("1.0.4-rc2")) > 0);
        QVERIFY(compareVersions(QStringLiteral("1.0.4-rc2"), QStringLiteral("1.0.4-rc1")) > 0);
        QVERIFY(isPrereleaseVersion(QStringLiteral("1.0.4-rc2")));
        QVERIFY(!isPrereleaseVersion(QStringLiteral("1.0.5")));
    }

    void selectsLatestStableFreeonReleaseForDesktop()
    {
        const QByteArray json = sampleReleasesJson();
        QVERIFY(!json.isEmpty());
        const QList<Release> releases = parseReleasesJson(json);
        const Release selected = selectRelease(releases, QStringLiteral("1.0.5"), Platform::Linux);
        QCOMPARE(selected.version, QStringLiteral("1.0.6"));
        QCOMPARE(installerAsset(selected, Platform::Linux).name, QStringLiteral("FreeonVPN_5.1.1.12_linux_x64.run"));
        QCOMPARE(sha256Asset(selected, QStringLiteral("FreeonVPN_5.1.1.12_linux_x64.run")).name,
                 QStringLiteral("FreeonVPN_5.1.1.12_linux_x64.run.sha256"));
        QVERIFY(installerAsset(selected, Platform::Linux).name != selected.version);
    }

    void doesNotOfferTheInstalledReleaseOrOfficialAmneziaAssets()
    {
        const QByteArray json = sampleReleasesJson();
        QVERIFY(!json.isEmpty());
        const QList<Release> releases = parseReleasesJson(json);
        QVERIFY(selectRelease(releases, QStringLiteral("1.0.6"), Platform::Windows).version.isEmpty());
        QVERIFY(selectRelease(releases, QStringLiteral("1.0.5"), Platform::MacOS).version.isEmpty());

        const Release current = selectRelease(releases, QStringLiteral("1.0.4"), Platform::Linux);
        QCOMPARE(current.version, QStringLiteral("1.0.6"));
        QVERIFY(!installerAsset(current, Platform::Linux).name.startsWith(QLatin1String("AmneziaVPN_")));
    }

    void ignoresPrereleasesOnStableInstallsAndUsesThemOnPrereleaseInstalls()
    {
        const QByteArray json = sampleReleasesJson();
        QVERIFY(!json.isEmpty());
        const QList<Release> releases = parseReleasesJson(json);
        QCOMPARE(selectRelease(releases, QStringLiteral("1.0.5"), Platform::Android).version, QStringLiteral("1.0.6"));
        QCOMPARE(selectRelease(releases, QStringLiteral("1.0.5-rc1"), Platform::Android).version,
                 QStringLiteral("1.0.6"));
        QCOMPARE(selectRelease(releases, QStringLiteral("1.0.6-rc0"), Platform::Android).version,
                 QStringLiteral("1.0.6"));
        QVERIFY(selectRelease(releases, QStringLiteral("1.0.6"), Platform::Android).version.isEmpty());
    }

    void parsesPublishedSha256Files()
    {
        const QByteArray linuxSha = QByteArrayLiteral(
                "cdc5cdb6a5ebae5115f96c13db5d796357667e48b0018c83e05ac1d7f0bc0d7d  FreeonVPN_5.1.1.11_linux_x64.run\n");
        QCOMPARE(parseSha256File(linuxSha, QStringLiteral("FreeonVPN_5.1.1.11_linux_x64.run")),
                 QStringLiteral("cdc5cdb6a5ebae5115f96c13db5d796357667e48b0018c83e05ac1d7f0bc0d7d"));
        QVERIFY(parseSha256File(linuxSha, QStringLiteral("FreeonVPN_5.1.1.11_windows_x64.exe")).isEmpty());

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("payload.bin"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("abc"), 3);
        file.close();
        QCOMPARE(sha256Hex(QByteArrayLiteral("abc")),
                 QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        QCOMPARE(sha256HexFile(path), sha256Hex(QByteArrayLiteral("abc")));
    }

    void rejectsNonGithubDownloadUrls()
    {
        QVERIFY(isAllowedGithubUrl(
                QUrl(QStringLiteral("https://api.github.com/repos/freeon1989/amnezia-client/releases"))));
        QVERIFY(isAllowedGithubUrl(QUrl(QStringLiteral("https://github.com/freeon1989/amnezia-client/releases/download/"
                                                       "v1.0.5/FreeonVPN_5.1.1.11_linux_x64.run"))));
        QVERIFY(!isAllowedGithubUrl(QUrl(QStringLiteral("https://amnezia.org/downloads/AmneziaVPN.exe"))));
        QVERIFY(!isAllowedGithubUrl(QUrl(QStringLiteral("http://github.com/freeon1989/amnezia-client/releases"))));
    }
};

QTEST_MAIN(TestGithubAppUpdate)
#include "testGithubAppUpdate.moc"
