#include "updateController.h"

#include <QDesktopServices>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include "amneziaApplication.h"
#include "core/utils/appUiConfig.h"
#include "core/utils/githubAppUpdate.h"
#include "core/utils/selfhosted/scriptsRegistry.h"
#include "logger.h"
#include "version.h"

#if defined(Q_OS_ANDROID)
    #include "platforms/android/android_controller.h"
#endif

namespace
{
    Logger logger("UpdateController");

#if defined(Q_OS_WINDOWS)
    const QString kInstallerLocalPath =
            QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/FreeonVPN_installer.exe";
#elif defined(Q_OS_MACOS) && !defined(MACOS_NE)
    const QString kInstallerLocalPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/FreeonVPN.pkg";
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    const QString kInstallerLocalPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/FreeonVPN.run";
#endif

    constexpr int kApiTimeoutMsecs = 30000;
    constexpr int kDownloadTimeoutMsecs = 0;
    constexpr int kMaxReleaseBytes = 2 * 1024 * 1024;
    constexpr int kMaxSha256Bytes = 4096;
    constexpr qint64 kMaxInstallerBytes = 400LL * 1024 * 1024;

    QString installedFreeonVersion()
    {
        return QStringLiteral(FREEONVPN_VERSION);
    }

    QNetworkRequest githubRequest(const QUrl &url, int timeoutMsecs)
    {
        QNetworkRequest request(url);
        request.setTransferTimeout(timeoutMsecs);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FreeonVPN/%1").arg(installedFreeonVersion()));
        request.setRawHeader("Accept", "application/vnd.github+json");
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        return request;
    }

    bool replyUrlAllowed(QNetworkReply *reply)
    {
        return github_app_update::isAllowedGithubUrl(reply->url());
    }
}

UpdateController::UpdateController(SecureAppSettingsRepository *appSettingsRepository, QObject *parent)
    : QObject(parent), m_appSettingsRepository(appSettingsRepository)
{
}

QString UpdateController::getVersion() const
{
    return m_version;
}

QString UpdateController::getReleaseDate() const
{
    return m_releaseDate;
}

QString UpdateController::getDescription() const
{
    return m_description;
}

QStringList UpdateController::getTags() const
{
    return m_tags;
}

QStringList UpdateController::getNewFeatures() const
{
    return m_newFeatures;
}

QStringList UpdateController::getImprovements() const
{
    return m_improvements;
}

QStringList UpdateController::getBugFixes() const
{
    return m_bugFixes;
}

UpdateState::State UpdateController::getUpdateState() const
{
    return m_updateState;
}

bool UpdateController::isStoreUpdate() const
{
#if defined(Q_OS_IOS) || defined(MACOS_NE)
    return true;
#elif defined(Q_OS_ANDROID)
    return AndroidController::instance()->isPlay();
#else
    return false;
#endif
}

void UpdateController::setUpdateState(UpdateState::State state)
{
    if (m_updateState == state) {
        return;
    }
    m_updateState = state;
    emit updateStateChanged();
}

bool UpdateController::isUpdateCheckRunning() const
{
    return m_updateCheckRunning;
}

void UpdateController::setUpdateCheckRunning(bool running)
{
    if (m_updateCheckRunning == running) {
        return;
    }
    m_updateCheckRunning = running;
    emit updateCheckRunningChanged();
}

void UpdateController::checkForUpdates()
{
#if !CLIENT_ENABLE_APP_UPDATES
    return;
#endif

    if (m_updateCheckRunning || !m_appSettingsRepository) {
        return;
    }
    setUpdateCheckRunning(true);

    const QUrl apiUrl = QUrl(QString::fromLatin1(github_app_update::kReleasesApiUrl));
    if (!github_app_update::isAllowedGithubUrl(apiUrl)) {
        setUpdateCheckRunning(false);
        emit updateCheckFailed();
        return;
    }

    QNetworkReply *reply = amnApp->networkManager()->get(githubRequest(apiUrl, kApiTimeoutMsecs));
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        setUpdateCheckRunning(false);

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || !replyUrlAllowed(reply) || httpStatus != 200) {
            logger.error() << "GitHub releases request failed, network error:" << static_cast<int>(reply->error())
                           << reply->errorString();
            logger.error() << "HTTP status:" << httpStatus;
            emit updateCheckFailed();
            return;
        }

        const QByteArray body = reply->readAll();
        if (body.size() > kMaxReleaseBytes) {
            logger.error() << "GitHub releases response is too large";
            emit updateCheckFailed();
            return;
        }

        const QList<github_app_update::Release> releases = github_app_update::parseReleasesJson(body);
        if (releases.isEmpty() && !QJsonDocument::fromJson(body).isArray()) {
            logger.error() << "GitHub releases response is not a release list";
            emit updateCheckFailed();
            return;
        }

        github_app_update::Platform platform = github_app_update::currentPlatform();
        if (isStoreUpdate()) {
            platform = github_app_update::Platform::Other;
        }
        const github_app_update::Release release =
                github_app_update::selectRelease(releases, installedFreeonVersion(), platform);
        if (release.version.isEmpty()) {
            logger.info() << "No application update available";
            emit updateNotFound();
            return;
        }

        const github_app_update::Asset installer =
                github_app_update::installerAsset(release, github_app_update::currentPlatform());
        const github_app_update::Asset sha256 = github_app_update::sha256Asset(release, installer.name);

        m_version = release.version;
        m_releaseDate = release.publishedDate;
        m_description = release.notes;
        m_tags.clear();
        m_newFeatures.clear();
        m_improvements.clear();
        m_bugFixes.clear();
        m_installerUrl = installer.downloadUrl;
        m_sha256Url = sha256.downloadUrl;
        m_installerFileName = installer.name;
        m_releasePageUrl = release.pageUrl;

        logger.info() << "Application update available:" << m_version;
        setUpdateState(UpdateState::State::Idle);
        emit updateFound();
    });
}

void UpdateController::openStorePage() const
{
#if defined(Q_OS_IOS)
    QDesktopServices::openUrl(QUrl(QLatin1String(APP_IOS_STORE_URL_FALLBACK)));
#elif defined(MACOS_NE)
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://apps.apple.com/app/id1600529900")));
#elif defined(Q_OS_ANDROID)
    QDesktopServices::openUrl(QUrl(
            QStringLiteral("https://play.google.com/store/apps/details?id=%1").arg(QLatin1String(APP_ANDROID_PACKAGE))));
#endif
}

void UpdateController::startUpdate()
{
    if (isStoreUpdate()) {
        openStorePage();
        return;
    }

#if defined(Q_OS_ANDROID)
    if (m_releasePageUrl.isEmpty() || !github_app_update::isAllowedGithubUrl(QUrl(m_releasePageUrl))) {
        logger.error() << "Release page URL is empty or not a GitHub URL";
        setUpdateState(UpdateState::State::DownloadError);
        return;
    }
    QDesktopServices::openUrl(QUrl(m_releasePageUrl));
#elif !defined(Q_OS_IOS) && !defined(MACOS_NE)
    downloadInstaller();
#endif
}

void UpdateController::downloadInstaller()
{
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS) && !defined(MACOS_NE)
    if (m_updateState == UpdateState::State::Downloading) {
        return;
    }

    if (m_installerUrl.isEmpty() || !github_app_update::isAllowedGithubUrl(QUrl(m_installerUrl))) {
        logger.error() << "Download URL is empty or not a GitHub URL";
        setUpdateState(UpdateState::State::DownloadError);
        return;
    }

    setUpdateState(UpdateState::State::Downloading);

    QNetworkReply *reply = amnApp->networkManager()->get(githubRequest(QUrl(m_installerUrl), kDownloadTimeoutMsecs));

    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();

        const int installerStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || !replyUrlAllowed(reply) || installerStatus != 200) {
            logger.error() << "Installer download failed, network error:" << static_cast<int>(reply->error())
                           << reply->errorString();
            logger.error() << "HTTP status:" << installerStatus;
            setUpdateState(UpdateState::State::DownloadError);
            return;
        }

        const QByteArray installerData = reply->readAll();
        if (installerData.isEmpty() || installerData.size() > kMaxInstallerBytes) {
            logger.error() << "Installer download is empty or too large";
            setUpdateState(UpdateState::State::DownloadError);
            return;
        }

        QFile file(kInstallerLocalPath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            logger.error() << "Failed to open installer file for writing:" << kInstallerLocalPath
                           << "Error:" << file.errorString();
            setUpdateState(UpdateState::State::DownloadError);
            return;
        }

        if (file.write(installerData) == -1) {
            logger.error() << "Failed to write installer data to file:" << kInstallerLocalPath
                           << "Error:" << file.errorString();
            file.close();
            setUpdateState(UpdateState::State::DownloadError);
            return;
        }

        file.close();

        if (m_sha256Url.isEmpty()) {
            setUpdateState(UpdateState::State::ReadyToInstall);
            return;
        }

        if (!github_app_update::isAllowedGithubUrl(QUrl(m_sha256Url))) {
            logger.error() << "SHA-256 URL is not a GitHub URL";
            QFile::remove(kInstallerLocalPath);
            setUpdateState(UpdateState::State::DownloadError);
            return;
        }

        QNetworkReply *shaReply = amnApp->networkManager()->get(githubRequest(QUrl(m_sha256Url), kApiTimeoutMsecs));
        QObject::connect(shaReply, &QNetworkReply::finished, this, [this, shaReply]() {
            shaReply->deleteLater();

            const int shaStatus = shaReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (shaReply->error() != QNetworkReply::NoError || !replyUrlAllowed(shaReply) || shaStatus != 200) {
                logger.error() << "SHA-256 download failed, network error:" << static_cast<int>(shaReply->error())
                               << shaReply->errorString();
                logger.error() << "HTTP status:" << shaStatus;
                QFile::remove(kInstallerLocalPath);
                setUpdateState(UpdateState::State::DownloadError);
                return;
            }

            const QByteArray shaBody = shaReply->readAll();
            if (shaBody.size() > kMaxSha256Bytes) {
                logger.error() << "SHA-256 file is too large";
                QFile::remove(kInstallerLocalPath);
                setUpdateState(UpdateState::State::DownloadError);
                return;
            }

            const QString expected = github_app_update::parseSha256File(shaBody, m_installerFileName);
            const QString actual = github_app_update::sha256HexFile(kInstallerLocalPath);
            if (expected.isEmpty() || actual.isEmpty() || expected != actual) {
                logger.error() << "Installer SHA-256 does not match the published checksum";
                QFile::remove(kInstallerLocalPath);
                setUpdateState(UpdateState::State::DownloadError);
                return;
            }

            setUpdateState(UpdateState::State::ReadyToInstall);
        });
    });
#endif
}

void UpdateController::installUpdate()
{
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS) && !defined(MACOS_NE)
    if (m_updateState != UpdateState::State::ReadyToInstall) {
        logger.error() << "Installer is not downloaded yet";
        return;
    }

    #if defined(Q_OS_WINDOWS)
    runWindowsInstaller(kInstallerLocalPath);
    #elif defined(Q_OS_MACOS) && !defined(MACOS_NE)
    runMacInstaller(kInstallerLocalPath);
    #elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    runLinuxInstaller(kInstallerLocalPath);
    #endif
#endif
}

#if defined(Q_OS_WINDOWS)
int UpdateController::runWindowsInstaller(const QString &installerPath)
{
    qint64 pid;
    bool success = QProcess::startDetached(installerPath, QStringList(), QString(), &pid);

    if (success) {
        logger.info() << "Installation process started with PID:" << pid;
    } else {
        logger.error() << "Failed to start installation process";
        return -1;
    }

    return 0;
}
#endif

#if defined(Q_OS_MACOS) && !defined(MACOS_NE)
int UpdateController::runMacInstaller(const QString &installerPath)
{
    QTemporaryDir extractDir;
    extractDir.setAutoRemove(false);
    if (!extractDir.isValid()) {
        logger.error() << "Failed to create temporary directory";
        return -1;
    }
    logger.info() << "Temporary directory created:" << extractDir.path();

    QString scriptPath = extractDir.path() + "/mac_installer.sh";
    QFile scriptFile(scriptPath);
    if (!scriptFile.open(QIODevice::WriteOnly)) {
        logger.error() << "Failed to create script file";
        return -1;
    }

    QString scriptContent = amnezia::scriptData(amnezia::ClientScriptType::mac_installer);
    if (scriptContent.isEmpty()) {
        logger.error() << "macOS installer script content is empty";
        scriptFile.close();
        return -1;
    }

    scriptFile.write(scriptContent.toUtf8());
    scriptFile.close();
    logger.info() << "Script file created:" << scriptPath;

    QFile::setPermissions(scriptPath, QFile::permissions(scriptPath) | QFile::ExeUser);

    qint64 pid;
    bool success = QProcess::startDetached(
            "/bin/bash", QStringList() << scriptPath << extractDir.path() << installerPath, extractDir.path(), &pid);

    if (success) {
        logger.info() << "Installation process started with PID:" << pid;
    } else {
        logger.error() << "Failed to start installation process";
        return -1;
    }

    return 0;
}
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
int UpdateController::runLinuxInstaller(const QString &installerPath)
{
    QFile::setPermissions(installerPath, QFile::permissions(installerPath) | QFile::ExeUser);

    qint64 pid;
    bool success = QProcess::startDetached(installerPath, QStringList(), QString(), &pid);

    if (success) {
        logger.info() << "Installation process started with PID:" << pid;
    } else {
        logger.error() << "Failed to start installation process";
        return -1;
    }

    return 0;
}
#endif
