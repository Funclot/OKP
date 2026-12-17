#pragma once
#include "rates.h"

#include <QDateTime>
#include <QHostAddress>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QUdpSocket>
#include <QUrl>

class QSystemTrayIcon;

class ProjectUdpSync final : public QObject {
    Q_OBJECT
public:
    explicit ProjectUdpSync(QObject *parent = nullptr, quint16 discoveryPort = 45455);
    ~ProjectUdpSync() override;
    bool start(quint16 port = 45454);
    void stop();
    bool isRunning() const;
    quint16 localPort() const;
    void broadcastHello();
    bool sendMessage(const QHostAddress &address, quint16 port, const QString &text);

signals:
    void messageReceived(QString text);
    void messageSent(QString text);
    void peerDiscovered(QHostAddress address, quint16 port);
    void peerLeft(QHostAddress address, quint16 port);
    void errorOccurred(QString error);

private:
    bool sendPacket(const QHostAddress &address, quint16 port, const QString &type,
                    const QString &text = {});
    void broadcast(const QString &type);
    void readPending(QUdpSocket &socket);
    QUdpSocket m_chat;
    QUdpSocket m_discovery;
    quint16 m_discoveryPort;
    QString m_instanceId;
    QSet<QString> m_peers;
};

class CurrencyApiClient final : public QObject {
    Q_OBJECT
public:
    explicit CurrencyApiClient(const QString &appData, QObject *parent = nullptr,
            const QUrl &endpoint = QUrl(QStringLiteral("https://www.cbr.ru/scripts/XML_daily.asp")),
            const QUrl &jsonEndpoint = QUrl(QStringLiteral("https://www.cbr-xml-daily.ru/daily_json.js")));
    void fetch(const QDate &date);
    void fetchJson();
    QString lastWarning() const { return m_lastWarning; }

signals:
    void ratesReceived(QList<Rate> rates, bool fromCache);
    void errorOccurred(QString error);

private:
    struct Cache {
        QDateTime fetched;
        QList<Rate> rates;
        bool fresh(const QDateTime &now) const;
    };
    void fetchFrom(const QDate &date, bool jsonSource);
    QString cachePath(const QDate &date, bool jsonSource) const;
    Cache readCache(const QDate &date, bool jsonSource) const;
    Cache latestCache(bool jsonSource) const;
    bool writeCache(const QDate &date, const QList<Rate> &rates, bool jsonSource);
    QNetworkAccessManager m_network;
    QString m_appData;
    QUrl m_endpoint;
    QUrl m_jsonEndpoint;
    QString m_lastWarning;
    bool m_busy = false;
};

void installCurrencyLogging(const QString &appData);
QString currencyPlatformSummary(const QString &appData);
bool currencyNotify(const QString &title, const QString &message, QSystemTrayIcon *tray = nullptr);
