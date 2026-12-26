#ifndef MONITOR_CLIENT_H
#define MONITOR_CLIENT_H

#include <QAbstractListModel>
#include <QHash>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "monitorResponseParser.h"
#include "monitorSshCollector.h"

class SecureQSettings;
class ServersController;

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
        Q_PROPERTY(bool enabled READ enabled NOTIFY snapshotChanged)
        Q_PROPERTY(bool reachable READ reachable NOTIFY snapshotChanged)
        Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
        Q_PROPERTY(QString statusText READ statusText NOTIFY snapshotChanged)
        Q_PROPERTY(QString statusPillText READ statusPillText NOTIFY snapshotChanged)
        Q_PROPERTY(QString bestServerName READ bestServerName NOTIFY snapshotChanged)
        Q_PROPERTY(QString bestServerHint READ bestServerHint NOTIFY snapshotChanged)
        Q_PROPERTY(bool blockAlert READ blockAlert NOTIFY snapshotChanged)
        Q_PROPERTY(QVariantList servers READ servers NOTIFY snapshotChanged)
        Q_PROPERTY(QStringList serverNames READ serverNames NOTIFY snapshotChanged)
        Q_PROPERTY(bool hasDevices READ hasDevices NOTIFY snapshotChanged)
        Q_PROPERTY(MonitorDeviceModel *devices READ devices CONSTANT)
        Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
        Q_PROPERTY(QString serverFilter READ serverFilter WRITE setServerFilter NOTIFY filterChanged)
        Q_PROPERTY(bool onlineOnly READ onlineOnly WRITE setOnlineOnly NOTIFY filterChanged)

    public:
        explicit MonitorController(SecureQSettings *settings, ServersController *serversController,
                                   QObject *parent = nullptr);

        bool enabled() const;
        bool reachable() const;
        bool refreshing() const;
        QString statusText() const;
        QString statusPillText() const;
        QString bestServerName() const;
        QString bestServerHint() const;
        bool blockAlert() const;
        QVariantList servers() const;
        QStringList serverNames() const;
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
        void reformat();

    signals:
        void snapshotChanged();
        void refreshingChanged();
        void filterChanged();

    private:
        QString languageTag() const;
        void applyTimer();
        void setRefreshing(bool refreshing);
        QVector<MonitorCollectTarget> collectTargets() const;
        void applyResults(const QVector<MonitorCollectResult> &results);
        void publish(const MonitorBundle &bundle);
        QString pingText(int pingMs) const;
        QString percentText(double value) const;
        QVector<MonitorDeviceRecord> deviceRecords(const QVector<MonitorDevice> &devices) const;
        void recommendBest(MonitorBundle *bundle) const;

        SecureQSettings *m_settings = nullptr;
        ServersController *m_serversController = nullptr;
        QTimer m_timer;
        MonitorDeviceModel m_devices;
        QHash<QString, MonitorNetSample> m_netSamples;
        MonitorBundle m_lastBundle;
        int m_generation = 0;
        bool m_screenActive = false;
        bool m_reachable = false;
        bool m_refreshing = false;
        bool m_hasDevices = false;
        bool m_hasLastBundle = false;
        bool m_sshLimited = false;
        QString m_statusText;
        QString m_statusPillText;
        QString m_bestServerName;
        QString m_bestServerHint;
        QVariantList m_servers;
        QStringList m_serverNames;
        QString m_searchText;
        QString m_serverFilter;
        bool m_onlineOnly = false;
    };

}

#endif
