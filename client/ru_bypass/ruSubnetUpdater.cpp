#include "ruSubnetUpdater.h"

#include "ruTrafficCatalog.h"

#include <QDebug>
#include <QDir>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>

namespace amnezia::ru_bypass
{

    namespace
    {

        constexpr QLatin1String ruSubnetJsonUrl(
                "https://raw.githubusercontent.com/freeon1989/amnezia-client/ru-subnets-data/ru-subnets.json");
        constexpr QLatin1String ruSubnetTextUrl(
                "https://raw.githubusercontent.com/freeon1989/amnezia-client/ru-subnets-data/ru-subnets.txt");

    }

    RuSubnetUpdater::RuSubnetUpdater(QObject *parent)
        : QObject(parent),
          m_network(new QNetworkAccessManager(this)),
          m_subnetCount(RuTrafficCatalog::builtinCidrs().size())
    {
        m_timer.setInterval(static_cast<int>(ruSubnetRefreshIntervalMs));
        m_timer.setTimerType(Qt::VeryCoarseTimer);
        connect(&m_timer, &QTimer::timeout, this, [this]() {
            if (m_autoUpdate)
                updateNow();
        });
    }

    QString RuSubnetUpdater::lastUpdated() const
    {
        return m_lastUpdated;
    }

    QString RuSubnetUpdater::source() const
    {
        return m_source;
    }

    int RuSubnetUpdater::subnetCount() const
    {
        return m_subnetCount;
    }

    bool RuSubnetUpdater::autoUpdateEnabled() const
    {
        return m_autoUpdate;
    }

    void RuSubnetUpdater::setAutoUpdateEnabled(bool enabled)
    {
        if (m_autoUpdate == enabled)
            return;

        m_autoUpdate = enabled;
        writeRuSubnetAutoUpdate(m_cacheDirectory, enabled);
        if (enabled) {
            m_timer.start();
            loadLocal();
            if (ruSubnetCacheIsStale(m_cacheDirectory))
                updateNow();
        } else {
            m_timer.stop();
            useBuiltinList();
        }
        emit autoUpdateEnabledChanged();
    }

    QString RuSubnetUpdater::updateStatus() const
    {
        return m_updateStatus;
    }

    bool RuSubnetUpdater::updating() const
    {
        return m_updating;
    }

    void RuSubnetUpdater::setCacheDirectory(const QString &directory)
    {
        m_cacheDirectory = directory;
        const bool enabled = readRuSubnetAutoUpdate(directory);
        if (m_autoUpdate != enabled) {
            m_autoUpdate = enabled;
            emit autoUpdateEnabledChanged();
        }
        loadLocal();
    }

    void RuSubnetUpdater::start()
    {
        if (m_cacheDirectory.isEmpty())
            m_cacheDirectory = defaultCacheDirectory();

        const bool enabled = readRuSubnetAutoUpdate(m_cacheDirectory);
        if (m_autoUpdate != enabled) {
            m_autoUpdate = enabled;
            emit autoUpdateEnabledChanged();
        }
        loadLocal();
        if (!m_autoUpdate) {
            m_timer.stop();
            return;
        }
        m_timer.start();
        if (ruSubnetCacheIsStale(m_cacheDirectory))
            updateNow();
    }

    void RuSubnetUpdater::updateNow()
    {
        if (m_updating)
            return;
        m_updating = true;
        m_updateStatus = QStringLiteral("loading");
        emit stateChanged();
        fetchJson();
    }

    bool RuSubnetUpdater::applyDownloadedJson(const QByteArray &bytes)
    {
        const RuSubnetDocument document = parseRuSubnetJson(bytes);
        if (!document.valid || !saveRuSubnetCache(m_cacheDirectory, bytes))
            return false;

        RuSubnetSelection selection;
        selection.origin = RuSubnetOrigin::Updated;
        selection.cidrs = document.cidrs;
        selection.updatedAt = document.updatedAt;
        selection.source = document.source;
        applySelection(selection);
        return true;
    }

    bool RuSubnetUpdater::applyDownloadedText(const QString &text)
    {
        const RuSubnetDocument document = parseRuSubnetText(text);
        if (!document.valid)
            return false;

        const QByteArray bytes = ruSubnetDocumentToJson(document);
        if (!saveRuSubnetCache(m_cacheDirectory, bytes))
            return false;

        RuSubnetSelection selection;
        selection.origin = RuSubnetOrigin::Updated;
        selection.cidrs = document.cidrs;
        selection.updatedAt = document.updatedAt;
        selection.source = document.source;
        applySelection(selection);
        return true;
    }

    QString RuSubnetUpdater::defaultCacheDirectory() const
    {
        const QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (root.isEmpty())
            return {};
        return QDir(root).filePath(QStringLiteral("ru-subnets"));
    }

    void RuSubnetUpdater::useBuiltinList()
    {
        RuSubnetSelection selection;
        selection.origin = RuSubnetOrigin::BuiltIn;
        selection.cidrs = RuTrafficCatalog::builtinCidrs();
        applySelection(selection);
    }

    void RuSubnetUpdater::loadLocal()
    {
        if (!m_autoUpdate) {
            useBuiltinList();
            return;
        }

        const RuSubnetDocument cached = parseRuSubnetJson(readRuSubnetCache(m_cacheDirectory));
        applySelection(selectRuSubnetList(RuSubnetDocument(), cached, RuTrafficCatalog::builtinCidrs()));
    }

    void RuSubnetUpdater::fetchJson()
    {
        QNetworkReply *reply = get(ruSubnetJsonUrl);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            const bool downloaded = reply->error() == QNetworkReply::NoError;
            const QByteArray body = downloaded ? reply->readAll() : QByteArray();
            reply->deleteLater();
            if (downloaded && applyDownloadedJson(body)) {
                m_updating = false;
                m_updateStatus = QStringLiteral("success");
                if (m_autoUpdate)
                    m_timer.start();
                emit stateChanged();
                return;
            }
            fetchText();
        });
    }

    void RuSubnetUpdater::fetchText()
    {
        QNetworkReply *reply = get(ruSubnetTextUrl);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            const bool downloaded = reply->error() == QNetworkReply::NoError;
            const QByteArray body = downloaded ? reply->readAll() : QByteArray();
            reply->deleteLater();
            if (downloaded && applyDownloadedText(QString::fromUtf8(body))) {
                m_updating = false;
                m_updateStatus = QStringLiteral("success");
                if (m_autoUpdate)
                    m_timer.start();
                emit stateChanged();
                return;
            }
            qWarning() << "RU subnet list update failed";
            finishFailure();
        });
    }

    void RuSubnetUpdater::applySelection(const RuSubnetSelection &selection)
    {
        if (selection.origin == RuSubnetOrigin::BuiltIn)
            RuTrafficCatalog::clearCidrOverride();
        else
            RuTrafficCatalog::replaceCidrs(selection.cidrs);

        m_source = ruSubnetOriginKey(selection.origin);
        m_lastUpdated = selection.updatedAt;
        m_subnetCount = selection.origin == RuSubnetOrigin::BuiltIn ? RuTrafficCatalog::builtinCidrs().size()
                                                                    : selection.cidrs.size();
        emit stateChanged();
    }

    void RuSubnetUpdater::finishFailure()
    {
        m_updating = false;
        m_updateStatus = QStringLiteral("error");
        loadLocal();
    }

    QNetworkReply *RuSubnetUpdater::get(const QString &url)
    {
        QNetworkRequest request { QUrl(url) };
        request.setTransferTimeout(20000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FreeonVPN"));
        return m_network->get(request);
    }

}
