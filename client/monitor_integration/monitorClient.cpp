#include "monitorClient.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>

#include "secureQSettings.h"

namespace amnezia::monitor
{

    namespace
    {

        constexpr QLatin1String kEnabledKey("Conf/monitorEnabled");
        constexpr QLatin1String kBaseUrlKey("Conf/monitorBaseUrl");
        constexpr QLatin1String kTokenKey("Conf/monitorAuthToken");
        constexpr QLatin1String kForegroundKey("Conf/monitorForegroundPollSec");
        constexpr QLatin1String kBackgroundKey("Conf/monitorBackgroundPollSec");
        constexpr QLatin1String kThemeSyncKey("Conf/monitorThemeSync");
        constexpr QLatin1String kPinnedKey("Conf/countryThemePinnedCode");
        constexpr QLatin1String kLanguageKey("Conf/appLanguage");
        constexpr char kDefaultBaseUrl[] = "http://127.0.0.1:8787";

        int clampPoll(int seconds)
        {
            if (seconds < 2)
                return 2;
            if (seconds > 3600)
                return 3600;
            return seconds;
        }

        QString cleanToken(QString token)
        {
            token = token.trimmed();
            token.remove(QLatin1Char('\n'));
            token.remove(QLatin1Char('\r'));
            return token.left(512);
        }

        QByteArray limitedBody(QNetworkReply *reply)
        {
            const QByteArray body = reply->readAll();
            if (body.size() > 4 * 1024 * 1024)
                return {};
            return body;
        }

    }

    MonitorDeviceModel::MonitorDeviceModel(QObject *parent) : QAbstractListModel(parent)
    {
    }

    int MonitorDeviceModel::rowCount(const QModelIndex &parent) const
    {
        if (parent.isValid())
            return 0;
        return m_rows.size();
    }

    int MonitorDeviceModel::count() const
    {
        return m_rows.size();
    }

    QVariant MonitorDeviceModel::data(const QModelIndex &index, int role) const
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};
        const MonitorDeviceRecord &row = m_rows.at(index.row());
        switch (role) {
        case NameRole:
        case Qt::DisplayRole: return row.name;
        case ServerRole: return row.server;
        case OnlineRole: return row.online;
        case HandshakeRole: return row.handshake;
        case RxRole: return row.rx;
        case TxRole: return row.tx;
        case ProtocolRole: return row.protocol;
        case VpnIpRole: return row.vpnIp;
        default: return {};
        }
    }

    QHash<int, QByteArray> MonitorDeviceModel::roleNames() const
    {
        return { { NameRole, "name" },           { ServerRole, "server" }, { OnlineRole, "online" },
                 { HandshakeRole, "handshake" }, { RxRole, "rx" },         { TxRole, "tx" },
                 { ProtocolRole, "protocol" },   { VpnIpRole, "vpnIp" } };
    }

    void MonitorDeviceModel::setDevices(const QVector<MonitorDeviceRecord> &devices)
    {
        if (devices == m_all)
            return;
        m_all = devices;
        rebuild();
    }

    void MonitorDeviceModel::setSearchText(const QString &text)
    {
        if (text == m_searchText)
            return;
        m_searchText = text;
        rebuild();
    }

    void MonitorDeviceModel::setServerFilter(const QString &server)
    {
        if (server == m_serverFilter)
            return;
        m_serverFilter = server;
        rebuild();
    }

    void MonitorDeviceModel::setOnlineOnly(bool onlineOnly)
    {
        if (onlineOnly == m_onlineOnly)
            return;
        m_onlineOnly = onlineOnly;
        rebuild();
    }

    QVector<MonitorDeviceRecord> MonitorDeviceModel::applyFilter(const QVector<MonitorDeviceRecord> &devices) const
    {
        QVector<MonitorDeviceRecord> filtered;
        const QString needle = m_searchText.trimmed();
        for (const MonitorDeviceRecord &device : devices) {
            if (m_onlineOnly && !device.online)
                continue;
            if (!m_serverFilter.isEmpty() && device.server.compare(m_serverFilter, Qt::CaseInsensitive) != 0)
                continue;
            if (!needle.isEmpty()) {
                const QString haystack = device.name + QLatin1Char(' ') + device.server;
                if (!haystack.contains(needle, Qt::CaseInsensitive))
                    continue;
            }
            filtered.append(device);
        }
        return filtered;
    }

    void MonitorDeviceModel::rebuild()
    {
        const QVector<MonitorDeviceRecord> filtered = applyFilter(m_all);
        if (filtered == m_rows)
            return;

        bool sameIdentity = filtered.size() == m_rows.size() && !filtered.isEmpty();
        for (int index = 0; sameIdentity && index < filtered.size(); ++index) {
            if (filtered.at(index).name != m_rows.at(index).name || filtered.at(index).server != m_rows.at(index).server)
                sameIdentity = false;
        }
        if (sameIdentity) {
            m_rows = filtered;
            emit dataChanged(this->index(0), this->index(m_rows.size() - 1));
            return;
        }

        beginResetModel();
        m_rows = filtered;
        endResetModel();
        emit countChanged();
    }

    MonitorController::MonitorController(SecureQSettings *settings, QObject *parent)
        : QObject(parent), m_settings(settings), m_timer(this), m_network(this), m_devices(this)
    {
        m_enabled = m_settings->value(kEnabledKey, true).toBool();
        m_baseUrl = m_settings->value(kBaseUrlKey, QString::fromLatin1(kDefaultBaseUrl)).toString();
        if (m_baseUrl.trimmed().isEmpty())
            m_baseUrl = QString::fromLatin1(kDefaultBaseUrl);
        m_authToken = m_settings->value(kTokenKey).toString();
        m_foregroundSec = clampPoll(m_settings->value(kForegroundKey, 10).toInt());
        m_backgroundSec = clampPoll(m_settings->value(kBackgroundKey, 30).toInt());
        m_themeSync = m_settings->value(kThemeSyncKey, false).toBool();

        m_timer.setTimerType(Qt::CoarseTimer);
        connect(&m_timer, &QTimer::timeout, this, &MonitorController::refresh);
        applyTimer();
        if (m_enabled)
            QTimer::singleShot(0, this, &MonitorController::refresh);
    }

    MonitorController::~MonitorController()
    {
        ++m_generation;
        const auto replies = m_network.findChildren<QNetworkReply *>();
        for (QNetworkReply *reply : replies) {
            reply->disconnect();
            reply->abort();
            reply->deleteLater();
        }
        m_replies.clear();
    }

    bool MonitorController::enabled() const
    {
        return m_enabled;
    }

    void MonitorController::setEnabled(bool enabled)
    {
        if (enabled == m_enabled)
            return;
        m_enabled = enabled;
        m_settings->setValue(kEnabledKey, enabled);
        emit enabledChanged();
        if (!enabled) {
            ++m_generation;
            abortGets();
            setRefreshing(false);
            m_timer.stop();
            return;
        }
        applyTimer();
        refresh();
    }

    QString MonitorController::baseUrl() const
    {
        return m_baseUrl;
    }

    void MonitorController::setBaseUrl(const QString &baseUrl)
    {
        const QString trimmed = baseUrl.trimmed().left(512);
        if (trimmed == m_baseUrl)
            return;
        m_baseUrl = trimmed;
        m_settings->setValue(kBaseUrlKey, trimmed);
        m_lastSyncedTheme.clear();
        clearPresentation();
        emit baseUrlChanged();
        emit snapshotChanged();
        if (m_enabled)
            refresh();
    }

    QString MonitorController::authToken() const
    {
        return m_authToken;
    }

    void MonitorController::setAuthToken(const QString &authToken)
    {
        const QString cleaned = cleanToken(authToken);
        if (cleaned == m_authToken)
            return;
        m_authToken = cleaned;
        m_settings->setValue(kTokenKey, cleaned);
        m_lastSyncedTheme.clear();
        emit authTokenChanged();
        if (m_themeSync)
            syncPinnedTheme();
    }

    int MonitorController::foregroundPollSeconds() const
    {
        return m_foregroundSec;
    }

    void MonitorController::setForegroundPollSeconds(int seconds)
    {
        const int clamped = clampPoll(seconds);
        if (clamped == m_foregroundSec)
            return;
        m_foregroundSec = clamped;
        m_settings->setValue(kForegroundKey, clamped);
        emit pollIntervalChanged();
        applyTimer();
    }

    int MonitorController::backgroundPollSeconds() const
    {
        return m_backgroundSec;
    }

    void MonitorController::setBackgroundPollSeconds(int seconds)
    {
        const int clamped = clampPoll(seconds);
        if (clamped == m_backgroundSec)
            return;
        m_backgroundSec = clamped;
        m_settings->setValue(kBackgroundKey, clamped);
        emit pollIntervalChanged();
        applyTimer();
    }

    bool MonitorController::themeSyncEnabled() const
    {
        return m_themeSync;
    }

    void MonitorController::setThemeSyncEnabled(bool enabled)
    {
        if (enabled == m_themeSync)
            return;
        m_themeSync = enabled;
        m_settings->setValue(kThemeSyncKey, enabled);
        emit themeSyncEnabledChanged();
        if (enabled)
            syncPinnedTheme();
        else if (!m_themeSyncNote.isEmpty()) {
            m_themeSyncNote.clear();
            emit themeSyncNoteChanged();
        }
    }

    bool MonitorController::reachable() const
    {
        return m_reachable;
    }

    bool MonitorController::refreshing() const
    {
        return m_refreshing;
    }

    QString MonitorController::statusText() const
    {
        return m_statusText;
    }

    QString MonitorController::statusPillText() const
    {
        return m_statusPillText;
    }

    QString MonitorController::bestServerName() const
    {
        return m_bestServerName;
    }

    QString MonitorController::bestServerHint() const
    {
        return m_bestServerHint;
    }

    bool MonitorController::blockAlert() const
    {
        return m_blockAlert;
    }

    QVariantList MonitorController::servers() const
    {
        return m_servers;
    }

    QStringList MonitorController::serverNames() const
    {
        return m_serverNames;
    }

    QString MonitorController::themeCode() const
    {
        return m_themeCode;
    }

    QString MonitorController::themeSyncNote() const
    {
        return m_themeSyncNote;
    }

    bool MonitorController::hasDevices() const
    {
        return m_hasDevices;
    }

    MonitorDeviceModel *MonitorController::devices()
    {
        return &m_devices;
    }

    QString MonitorController::searchText() const
    {
        return m_searchText;
    }

    void MonitorController::setSearchText(const QString &text)
    {
        if (text == m_searchText)
            return;
        m_searchText = text;
        m_devices.setSearchText(text.trimmed());
        emit filterChanged();
    }

    QString MonitorController::serverFilter() const
    {
        return m_serverFilter;
    }

    void MonitorController::setServerFilter(const QString &server)
    {
        if (server == m_serverFilter)
            return;
        m_serverFilter = server;
        m_devices.setServerFilter(server);
        emit filterChanged();
    }

    bool MonitorController::onlineOnly() const
    {
        return m_onlineOnly;
    }

    void MonitorController::setOnlineOnly(bool onlineOnly)
    {
        if (onlineOnly == m_onlineOnly)
            return;
        m_onlineOnly = onlineOnly;
        m_devices.setOnlineOnly(onlineOnly);
        emit filterChanged();
    }

    void MonitorController::refresh()
    {
        if (!m_enabled)
            return;
        const int generation = ++m_generation;
        abortGets();
        m_peersTried = false;
        m_detailsLeft = 0;
        m_detailBodies.clear();
        if (!endpointValid()) {
            showInvalid();
            return;
        }
        setRefreshing(true);
        get(generation, QStringLiteral("/api/health"), [this, generation](const HttpResult &result) {
            if (generation != m_generation)
                return;
            if (!result.transportOk) {
                showOffline();
                return;
            }
            if (!parseHealth(result.body).ok) {
                if (result.httpStatus == 404) {
                    get(generation, QStringLiteral("/api/status"), [this, generation](const HttpResult &status) {
                        if (generation != m_generation)
                            return;
                        if (!status.transportOk || !parseHealth(status.body).ok) {
                            showOffline();
                            return;
                        }
                        loadServers(generation, status.body);
                    });
                    return;
                }
                showOffline();
                return;
            }
            loadServers(generation, result.body);
        });
    }

    void MonitorController::setScreenActive(bool active)
    {
        if (active == m_screenActive)
            return;
        m_screenActive = active;
        applyTimer();
        if (active && m_enabled)
            refresh();
    }

    void MonitorController::openMonitor()
    {
        const QUrl url(m_baseUrl);
        if (!url.isValid() || (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))
            || url.host().isEmpty()) {
            showInvalid();
            return;
        }
        QDesktopServices::openUrl(url);
    }

    void MonitorController::setVpnConnected(bool connected)
    {
        if (connected == m_vpnConnected)
            return;
        m_vpnConnected = connected;
        if (connected)
            syncPinnedTheme();
    }

    void MonitorController::syncPinnedTheme()
    {
        if (!m_themeSync || !m_vpnConnected || !endpointValid())
            return;
        const QString code = m_settings->value(kPinnedKey).toString().trimmed().toLower();
        if (code.size() != 2 || !code.at(0).isLetter() || !code.at(1).isLetter())
            return;
        if (code == m_lastSyncedTheme)
            return;
        postTheme(code);
    }

    void MonitorController::reformat()
    {
        if (!m_hasLastInput)
            return;
        publish(parseMonitorBundle(m_lastInput), m_serversFailed);
    }

    QString MonitorController::languageTag() const
    {
        return m_settings->value(kLanguageKey, QLocale::system().name()).toString();
    }

    QUrl MonitorController::makeUrl(const QString &path) const
    {
        const QUrl base(m_baseUrl);
        if (!base.isValid() || (base.scheme() != QLatin1String("http") && base.scheme() != QLatin1String("https"))
            || base.host().isEmpty())
            return {};
        return base.resolved(QUrl(path));
    }

    bool MonitorController::endpointValid() const
    {
        return makeUrl(QStringLiteral("/api/health")).isValid();
    }

    void MonitorController::applyTimer()
    {
        if (!m_enabled) {
            m_timer.stop();
            return;
        }
        const int seconds = m_screenActive ? m_foregroundSec : m_backgroundSec;
        m_timer.setInterval(seconds * 1000);
        if (!m_timer.isActive())
            m_timer.start();
    }

    void MonitorController::setRefreshing(bool refreshing)
    {
        if (refreshing == m_refreshing)
            return;
        m_refreshing = refreshing;
        emit refreshingChanged();
    }

    void MonitorController::abortGets()
    {
        const QVector<QNetworkReply *> replies = m_replies;
        for (QNetworkReply *reply : replies)
            reply->abort();
    }

    void MonitorController::get(int generation, const QString &path, const std::function<void(const HttpResult &)> &done)
    {
        const QUrl url = makeUrl(path);
        if (!url.isValid()) {
            HttpResult result;
            done(result);
            return;
        }
        QNetworkRequest request(url);
        request.setTransferTimeout(2500);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FreeonVPN"));
        if (!m_authToken.isEmpty())
            request.setRawHeader("X-Amnezia-Token", m_authToken.toUtf8());

        QNetworkReply *reply = m_network.get(request);
        m_replies.append(reply);
        connect(reply, &QNetworkReply::finished, this, [this, reply, generation, done]() {
            m_replies.removeOne(reply);
            reply->deleteLater();
            if (generation != m_generation)
                return;
            HttpResult result;
            result.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            result.transportOk = reply->error() == QNetworkReply::NoError || result.httpStatus > 0;
            if (result.transportOk)
                result.body = limitedBody(reply);
            done(result);
        });
    }

    void MonitorController::postTheme(const QString &countryCode)
    {
        const QUrl url = makeUrl(QStringLiteral("/api/appearance"));
        if (!url.isValid())
            return;
        QNetworkRequest request(url);
        request.setTransferTimeout(2500);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FreeonVPN"));
        if (!m_authToken.isEmpty())
            request.setRawHeader("X-Amnezia-Token", m_authToken.toUtf8());

        QJsonObject payload;
        payload.insert(QStringLiteral("theme_override"), countryCode);
        const QByteArray body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
        QNetworkReply *reply = m_network.post(request, body);
        connect(reply, &QNetworkReply::finished, this, [this, reply, countryCode]() {
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool ok = reply->error() == QNetworkReply::NoError && status >= 200 && status < 300;
            if (ok) {
                m_lastSyncedTheme = countryCode;
                if (!m_themeSyncNote.isEmpty()) {
                    m_themeSyncNote.clear();
                    emit themeSyncNoteChanged();
                }
                return;
            }
            if (status == 403) {
                const QString note = tr("Theme sync needs the AmneziaMonitor token");
                if (note != m_themeSyncNote) {
                    m_themeSyncNote = note;
                    emit themeSyncNoteChanged();
                }
            }
        });
    }

    void MonitorController::showOffline()
    {
        m_reachable = false;
        m_statusText = tr("AmneziaMonitor is not running");
        m_statusPillText.clear();
        setRefreshing(false);
        emit snapshotChanged();
    }

    void MonitorController::showInvalid()
    {
        m_reachable = false;
        m_statusText = tr("Monitor address is invalid");
        m_statusPillText.clear();
        setRefreshing(false);
        emit snapshotChanged();
    }

    void MonitorController::loadServers(int generation, const QByteArray &healthBody)
    {
        m_healthBody = healthBody;
        get(generation, QStringLiteral("/api/servers"), [this, generation, healthBody](const HttpResult &result) {
            if (generation != m_generation)
                return;
            m_serversFailed = !result.transportOk || result.httpStatus >= 400;
            if (!m_serversFailed)
                m_serversBody = result.body;
            else if (parseHealth(healthBody).ok)
                m_serversBody = healthBody;
            else
                m_serversBody.clear();
            loadOverview(generation);
        });
    }

    void MonitorController::loadOverview(int generation)
    {
        get(generation, QStringLiteral("/api/overview"), [this, generation](const HttpResult &result) {
            if (generation != m_generation)
                return;
            m_overviewBody = result.transportOk && result.httpStatus < 400 ? result.body : QByteArray();
            loadDetails(generation);
        });
    }

    void MonitorController::loadDetails(int generation)
    {
        const MonitorBundle preview = parseMonitorBundle([&]() {
            MonitorParseInput input;
            input.transportOk = true;
            input.health = m_healthBody;
            input.servers = m_serversBody;
            input.overview = m_overviewBody;
            input.nowSec = QDateTime::currentSecsSinceEpoch();
            return input;
        }());

        QStringList names;
        for (const MonitorServer &server : preview.servers) {
            if (!server.name.isEmpty())
                names.append(server.name);
            if (names.size() >= 32)
                break;
        }
        if (names.isEmpty()) {
            if (preview.devices.isEmpty())
                loadPeers(generation, QStringLiteral("/api/peers"));
            else
                assemble(generation, {});
            return;
        }

        m_detailBodies.clear();
        m_detailsLeft = names.size();
        for (const QString &name : names) {
            QUrl url = makeUrl(QStringLiteral("/api/server"));
            QUrlQuery query(url);
            query.addQueryItem(QStringLiteral("name"), name);
            url.setQuery(query);
            QNetworkRequest request(url);
            request.setTransferTimeout(2500);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
            request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
            request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FreeonVPN"));
            if (!m_authToken.isEmpty())
                request.setRawHeader("X-Amnezia-Token", m_authToken.toUtf8());
            QNetworkReply *reply = m_network.get(request);
            m_replies.append(reply);
            connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
                m_replies.removeOne(reply);
                reply->deleteLater();
                if (generation != m_generation)
                    return;
                const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                const bool transportOk = reply->error() == QNetworkReply::NoError || status > 0;
                if (transportOk && status < 400) {
                    const QByteArray body = limitedBody(reply);
                    if (!body.isEmpty())
                        m_detailBodies.append(body);
                }
                if (--m_detailsLeft == 0)
                    finishDetails(generation);
            });
        }
    }

    void MonitorController::finishDetails(int generation)
    {
        if (generation != m_generation)
            return;
        MonitorParseInput input;
        input.transportOk = true;
        input.health = m_healthBody;
        input.servers = m_serversBody;
        input.overview = m_overviewBody;
        input.serverDetails = m_detailBodies;
        input.nowSec = QDateTime::currentSecsSinceEpoch();
        if (parseMonitorBundle(input).devices.isEmpty()) {
            loadPeers(generation, QStringLiteral("/api/peers"));
            return;
        }
        assemble(generation, {});
    }

    void MonitorController::loadPeers(int generation, const QString &path)
    {
        if (m_peersTried && path.endsWith(QLatin1String("/api/peers"))) {
            assemble(generation, {});
            return;
        }
        if (path.endsWith(QLatin1String("/api/peers")))
            m_peersTried = true;
        get(generation, path, [this, generation, path](const HttpResult &result) {
            if (generation != m_generation)
                return;
            const bool useful = result.transportOk && result.httpStatus < 400 && !result.body.isEmpty();
            if (!useful && path.endsWith(QLatin1String("/api/peers"))) {
                loadPeers(generation, QStringLiteral("/api/clients"));
                return;
            }
            assemble(generation, useful ? result.body : QByteArray());
        });
    }

    void MonitorController::assemble(int generation, const QByteArray &peersBody)
    {
        if (generation != m_generation)
            return;
        MonitorParseInput input;
        input.transportOk = true;
        input.health = m_healthBody;
        input.servers = m_serversBody;
        input.overview = m_overviewBody;
        input.serverDetails = m_detailBodies;
        input.peers = peersBody;
        input.nowSec = QDateTime::currentSecsSinceEpoch();
        m_lastInput = input;
        m_hasLastInput = true;
        publish(parseMonitorBundle(input), m_serversFailed);
        setRefreshing(false);
        syncPinnedTheme();
    }

    void MonitorController::publish(const MonitorBundle &bundle, bool serversFailed)
    {
        m_serversFailed = serversFailed;
        m_reachable = bundle.reachable;
        m_blockAlert = bundle.blockAlert;
        m_hasDevices = !bundle.devices.isEmpty();
        m_bestServerName = bundle.bestName;
        m_themeCode = bundle.themeCode;

        if (!bundle.reachable)
            m_statusText = tr("AmneziaMonitor is not running");
        else if (serversFailed && bundle.servers.isEmpty())
            m_statusText = tr("Monitor returned an error");
        else
            m_statusText.clear();

        int headlinePing = bundle.bestPingMs;
        double headlineCpu = bundle.bestCpu;
        if (headlinePing < 0 || headlineCpu < 0) {
            for (const MonitorServer &server : bundle.servers) {
                if (!server.online)
                    continue;
                if (headlinePing < 0)
                    headlinePing = server.pingMs;
                if (headlineCpu < 0)
                    headlineCpu = server.cpu;
                break;
            }
        }

        if (!bundle.reachable)
            m_statusPillText.clear();
        else if (bundle.blockAlert)
            m_statusPillText = tr("Monitor · %1 · CPU %2 · block").arg(pingText(headlinePing), percentText(headlineCpu));
        else
            m_statusPillText = tr("Monitor · %1 · CPU %2").arg(pingText(headlinePing), percentText(headlineCpu));

        if (!bundle.bestText.isEmpty())
            m_bestServerHint = bundle.bestText;
        else if (!bundle.bestName.isEmpty()) {
            double load = -1;
            if (bundle.bestCpu >= 0)
                load = bundle.bestCpu;
            if (bundle.bestRam >= 0)
                load = load < 0 ? bundle.bestRam : qMax(load, bundle.bestRam);
            const QString loadText = load < 0 ? QStringLiteral("—") : QString::number(qRound(load)) + QLatin1Char('%');
            m_bestServerHint =
                    tr("Best now: %1 · %2 · load %3").arg(bundle.bestName, pingText(bundle.bestPingMs), loadText);
        } else {
            m_bestServerHint.clear();
        }

        m_servers.clear();
        m_serverNames.clear();
        for (const MonitorServer &server : bundle.servers) {
            QVariantMap map;
            map.insert(QStringLiteral("name"), server.name);
            map.insert(QStringLiteral("host"), server.host);
            map.insert(QStringLiteral("online"), server.online);
            map.insert(QStringLiteral("pingText"), pingText(server.pingMs));
            map.insert(QStringLiteral("cpuText"), percentText(server.cpu));
            map.insert(QStringLiteral("ramText"), percentText(server.ram));
            map.insert(QStringLiteral("blockAlert"), server.blockAlert);
            map.insert(QStringLiteral("peersOnline"), server.peersOnline);
            map.insert(QStringLiteral("peersTotal"), server.peersTotal);
            map.insert(QStringLiteral("themeCode"), server.themeCode);
            m_servers.append(map);
            m_serverNames.append(server.name);
        }
        if (!m_serverFilter.isEmpty()) {
            bool known = false;
            for (const QString &name : m_serverNames) {
                if (name.compare(m_serverFilter, Qt::CaseInsensitive) == 0) {
                    known = true;
                    break;
                }
            }
            if (!known)
                setServerFilter(QString());
        }
        m_devices.setDevices(deviceRecords(bundle.devices));
        emit snapshotChanged();
    }

    void MonitorController::clearPresentation()
    {
        m_reachable = false;
        m_blockAlert = false;
        m_hasDevices = false;
        m_serversFailed = false;
        m_statusText.clear();
        m_statusPillText.clear();
        m_bestServerName.clear();
        m_bestServerHint.clear();
        m_themeCode.clear();
        m_servers.clear();
        m_serverNames.clear();
        m_hasLastInput = false;
        m_lastInput = {};
        m_devices.setDevices({});
    }

    QString MonitorController::pingText(int pingMs) const
    {
        if (pingMs < 0)
            return QStringLiteral("—");
        return tr("%1 ms").arg(pingMs);
    }

    QString MonitorController::percentText(double value) const
    {
        if (value < 0)
            return QStringLiteral("—");
        return QString::number(qRound(value)) + QLatin1Char('%');
    }

    QVector<MonitorDeviceRecord> MonitorController::deviceRecords(const QVector<MonitorDevice> &devices) const
    {
        const QString language = languageTag();
        QVector<MonitorDeviceRecord> records;
        records.reserve(devices.size());
        for (const MonitorDevice &device : devices) {
            MonitorDeviceRecord record;
            record.name = device.name.isEmpty() ? QStringLiteral("—") : device.name;
            record.server = device.server;
            record.online = device.online;
            record.handshake = formatHandshakeAge(device.handshakeAgeSec, device.online, language);
            record.rx = device.hasRx ? formatTrafficBytes(device.rxBytes) : QStringLiteral("—");
            record.tx = device.hasTx ? formatTrafficBytes(device.txBytes) : QStringLiteral("—");
            record.protocol = device.protocol;
            record.vpnIp = device.vpnIp;
            records.append(record);
        }
        return records;
    }

}
