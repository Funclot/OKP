#pragma once
#include <QObject>
#include <QHostAddress>
#include <QSet>
#include <QUdpSocket>

// Обнаруживает экземпляры в локальной сети и обменивается короткими сообщениями.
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
