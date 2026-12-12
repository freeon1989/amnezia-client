#ifndef MONITOR_CLIENT_H
#define MONITOR_CLIENT_H

#include <functional>

#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QVariantList>

#include "monitorResponseParser.h"

class QNetworkReply;

class SecureQSettings;

namespace amnezia::monitor
{

    struct MonitorDeviceRecord
    {
        QString name;
        QString server;
        bool online = false;
        QString handshake;
        QString rx;
        QString tx;
        QString protocol;
        QString vpnIp;

        bool operator==(const MonitorDeviceRecord &other) const
        {
            return name == other.name && server == other.server && online == other.online && handshake == other.handshake
                    && rx == other.rx && tx == other.tx && protocol == other.protocol && vpnIp == other.vpnIp;
        }
    };

    class MonitorDeviceModel : public QAbstractListModel
    {
        Q_OBJECT
        Q_PROPERTY(int count READ count NOTIFY countChanged)

    public:
        enum Roles {
            NameRole = Qt::UserRole + 1,
            ServerRole,
            OnlineRole,
            HandshakeRole,
            RxRole,
            TxRole,
            ProtocolRole,
            VpnIpRole
        };

        explicit MonitorDeviceModel(QObject *parent = nullptr);

        int rowCount(const QModelIndex &parent = QModelIndex()) const override;
        QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
        QHash<int, QByteArray> roleNames() const override;
        int count() const;

        void setDevices(const QVector<MonitorDeviceRecord> &devices);
        void setSearchText(const QString &text);
        void setServerFilter(const QString &server);
        void setOnlineOnly(bool onlineOnly);

    signals:
        void countChanged();

    private:
        QVector<MonitorDeviceRecord> applyFilter(const QVector<MonitorDeviceRecord> &devices) const;
        void rebuild();

        QVector<MonitorDeviceRecord> m_all;
        QVector<MonitorDeviceRecord> m_rows;
        QString m_searchText;
        QString m_serverFilter;
        bool m_onlineOnly = false;
    };

    class MonitorController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
        Q_PROPERTY(QString baseUrl READ baseUrl WRITE setBaseUrl NOTIFY baseUrlChanged)
        Q_PROPERTY(QString authToken READ authToken WRITE setAuthToken NOTIFY authTokenChanged)
        Q_PROPERTY(int foregroundPollSeconds READ foregroundPollSeconds WRITE setForegroundPollSeconds NOTIFY
                           pollIntervalChanged)
        Q_PROPERTY(int backgroundPollSeconds READ backgroundPollSeconds WRITE setBackgroundPollSeconds NOTIFY
                           pollIntervalChanged)
        Q_PROPERTY(bool themeSyncEnabled READ themeSyncEnabled WRITE setThemeSyncEnabled NOTIFY themeSyncEnabledChanged)
        Q_PROPERTY(bool reachable READ reachable NOTIFY snapshotChanged)
        Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
        Q_PROPERTY(QString statusText READ statusText NOTIFY snapshotChanged)
        Q_PROPERTY(QString statusPillText READ statusPillText NOTIFY snapshotChanged)
        Q_PROPERTY(QString bestServerName READ bestServerName NOTIFY snapshotChanged)
        Q_PROPERTY(QString bestServerHint READ bestServerHint NOTIFY snapshotChanged)
        Q_PROPERTY(bool blockAlert READ blockAlert NOTIFY snapshotChanged)
        Q_PROPERTY(QVariantList servers READ servers NOTIFY snapshotChanged)
        Q_PROPERTY(QStringList serverNames READ serverNames NOTIFY snapshotChanged)
        Q_PROPERTY(QString themeCode READ themeCode NOTIFY snapshotChanged)
        Q_PROPERTY(QString themeSyncNote READ themeSyncNote NOTIFY themeSyncNoteChanged)
        Q_PROPERTY(bool hasDevices READ hasDevices NOTIFY snapshotChanged)
        Q_PROPERTY(MonitorDeviceModel *devices READ devices CONSTANT)
        Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
        Q_PROPERTY(QString serverFilter READ serverFilter WRITE setServerFilter NOTIFY filterChanged)
        Q_PROPERTY(bool onlineOnly READ onlineOnly WRITE setOnlineOnly NOTIFY filterChanged)

    public:
        explicit MonitorController(SecureQSettings *settings, QObject *parent = nullptr);
        ~MonitorController() override;

        bool enabled() const;
        void setEnabled(bool enabled);
        QString baseUrl() const;
        void setBaseUrl(const QString &baseUrl);
        QString authToken() const;
        void setAuthToken(const QString &authToken);
        int foregroundPollSeconds() const;
        void setForegroundPollSeconds(int seconds);
        int backgroundPollSeconds() const;
        void setBackgroundPollSeconds(int seconds);
        bool themeSyncEnabled() const;
        void setThemeSyncEnabled(bool enabled);
        bool reachable() const;
        bool refreshing() const;
        QString statusText() const;
        QString statusPillText() const;
        QString bestServerName() const;
        QString bestServerHint() const;
        bool blockAlert() const;
        QVariantList servers() const;
        QStringList serverNames() const;
        QString themeCode() const;
        QString themeSyncNote() const;
        bool hasDevices() const;
        MonitorDeviceModel *devices();
        QString searchText() const;
        void setSearchText(const QString &text);
        QString serverFilter() const;
        void setServerFilter(const QString &server);
        bool onlineOnly() const;
        void setOnlineOnly(bool onlineOnly);

    public slots:
        void refresh();
        void setScreenActive(bool active);
        void openMonitor();
        void setVpnConnected(bool connected);
        void syncPinnedTheme();
        void reformat();

    signals:
        void enabledChanged();
        void baseUrlChanged();
        void authTokenChanged();
        void pollIntervalChanged();
        void themeSyncEnabledChanged();
        void snapshotChanged();
        void refreshingChanged();
        void themeSyncNoteChanged();
        void filterChanged();

    private:
        struct HttpResult
        {
            bool transportOk = false;
            int httpStatus = 0;
            QByteArray body;
        };

        QString languageTag() const;
        QUrl makeUrl(const QString &path) const;
        bool endpointValid() const;
        void applyTimer();
        void setRefreshing(bool refreshing);
        void abortGets();
        void get(int generation, const QString &path, const std::function<void(const HttpResult &)> &done);
        void postTheme(const QString &countryCode);
        void showOffline();
        void showInvalid();
        void loadServers(int generation, const QByteArray &healthBody);
        void loadOverview(int generation);
        void loadDetails(int generation);
        void finishDetails(int generation);
        void loadPeers(int generation, const QString &path);
        void assemble(int generation, const QByteArray &peersBody);
        void publish(const MonitorBundle &bundle, bool serversFailed);
        void clearPresentation();
        QString pingText(int pingMs) const;
        QString percentText(double value) const;
        QVector<MonitorDeviceRecord> deviceRecords(const QVector<MonitorDevice> &devices) const;

        SecureQSettings *m_settings = nullptr;
        QTimer m_timer;
        QNetworkAccessManager m_network;
        MonitorDeviceModel m_devices;
        QVector<QNetworkReply *> m_replies;
        int m_generation = 0;
        bool m_enabled = true;
        QString m_baseUrl;
        QString m_authToken;
        int m_foregroundSec = 10;
        int m_backgroundSec = 30;
        bool m_themeSync = false;
        bool m_screenActive = false;
        bool m_vpnConnected = false;
        bool m_reachable = false;
        bool m_refreshing = false;
        bool m_blockAlert = false;
        bool m_hasDevices = false;
        bool m_serversFailed = false;
        bool m_peersTried = false;
        int m_detailsLeft = 0;
        QString m_statusText;
        QString m_statusPillText;
        QString m_bestServerName;
        QString m_bestServerHint;
        QString m_themeSyncNote;
        QString m_themeCode;
        QString m_lastSyncedTheme;
        QVariantList m_servers;
        QStringList m_serverNames;
        QString m_searchText;
        QString m_serverFilter;
        bool m_onlineOnly = false;
        QByteArray m_healthBody;
        QByteArray m_serversBody;
        QByteArray m_overviewBody;
        QVector<QByteArray> m_detailBodies;
        MonitorParseInput m_lastInput;
        bool m_hasLastInput = false;
    };

}

#endif
