#include "udpsync.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QUuid>

namespace {
constexpr int MAX_PORT = 65535;
constexpr int PACKET_LIMIT = 1400;
const QString PROTOCOL_VERSION = QStringLiteral("currency-v1");
}

ProjectUdpSync::ProjectUdpSync(QObject *parent, quint16 discoveryPort)
    : QObject(parent), m_discoveryPort(discoveryPort),
      m_instanceId(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    // Локальные UDP-датаграммы не проходят через системный HTTP-прокси.
    m_chat.setProxy(QNetworkProxy::NoProxy);
    m_discovery.setProxy(QNetworkProxy::NoProxy);
    connect(&m_chat, &QUdpSocket::readyRead, this, [this] { readPending(m_chat); });
    connect(&m_discovery, &QUdpSocket::readyRead, this, [this] { readPending(m_discovery); });
}

ProjectUdpSync::~ProjectUdpSync()
{
    stop();
}

// Привязывает личный порт для чата и общий порт поиска соседей.
bool ProjectUdpSync::start(quint16 port)
{
    if (isRunning()) stop();
    if (port == m_discoveryPort && port != 0) {
        emit errorOccurred(QStringLiteral("Порт %1 занят объявлением соседей; выберите другой.").arg(port));
        return false;
    }
    if (!m_chat.bind(QHostAddress(QHostAddress::AnyIPv4), port, QUdpSocket::DontShareAddress)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть UDP-порт: %1").arg(m_chat.errorString()));
        return false;
    }
    if (!m_discovery.bind(QHostAddress(QHostAddress::AnyIPv4), m_discoveryPort,
            QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        const QString error = m_discovery.errorString();
        m_chat.close();
        emit errorOccurred(QStringLiteral("Не удалось запустить поиск соседей: %1").arg(error));
        return false;
    }
    broadcastHello();
    return true;
}

// Сначала сообщает об уходе, потом освобождает оба сокета.
void ProjectUdpSync::stop()
{
    if (isRunning()) broadcast(QStringLiteral("bye"));
    m_discovery.close();
    m_chat.close();
    m_peers.clear();
}

bool ProjectUdpSync::isRunning() const
{
    return m_chat.state() == QAbstractSocket::BoundState;
}

quint16 ProjectUdpSync::localPort() const
{
    return m_chat.localPort();
}

// Stamp outgoing packets with this instance's identity and message port.
bool ProjectUdpSync::sendPacket(const QHostAddress &address, quint16 port,
                                const QString &type, const QString &text)
{
    if (!isRunning() || !port || address.protocol() != QAbstractSocket::IPv4Protocol) return false;
    const QByteArray packet = QJsonDocument(QJsonObject{
        {QStringLiteral("protocol"), PROTOCOL_VERSION}, {QStringLiteral("instance"), m_instanceId},
        {QStringLiteral("type"), type}, {QStringLiteral("text"), text}
    }).toJson(QJsonDocument::Compact);
    return packet.size() <= PACKET_LIMIT && m_chat.writeDatagram(packet, address, port) == packet.size();
}

// Обходит доступные IPv4-интерфейсы и использует их широковещательный адрес.
void ProjectUdpSync::broadcast(const QString &type)
{
    QSet<QHostAddress> targets{QHostAddress(QHostAddress::Broadcast)};
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsUp) ||
            !iface.flags().testFlag(QNetworkInterface::CanBroadcast)) continue;
        for (const auto &entry : iface.addressEntries()) {
            if (entry.broadcast().protocol() == QAbstractSocket::IPv4Protocol)
                targets.insert(entry.broadcast());
        }
    }
    bool sent = false;
    for (const auto &address : targets) sent = sendPacket(address, m_discoveryPort, type) || sent;
    if (!sent && type == QStringLiteral("hello"))
        emit errorOccurred(QStringLiteral("Поиск по сети не удался: %1").arg(m_chat.errorString()));
}

void ProjectUdpSync::broadcastHello()
{
    if (!isRunning()) { emit errorOccurred(QStringLiteral("Сначала запустите UDP.")); return; }
    broadcast(QStringLiteral("hello"));
}

// Validate the peer and report whether Qt accepted the outgoing datagram.
bool ProjectUdpSync::sendMessage(const QHostAddress &address, quint16 port, const QString &text)
{
    if (!isRunning() || !port || address.protocol() != QAbstractSocket::IPv4Protocol ||
            address == QHostAddress::AnyIPv4 || address == QHostAddress::Broadcast ||
            address.isMulticast() || port == m_discoveryPort || text.trimmed().isEmpty()) {
        emit errorOccurred(QStringLiteral("Укажите IPv4, личный порт получателя и текст сообщения."));
        return false;
    }
    if (!sendPacket(address, port, QStringLiteral("message"), text)) {
        emit errorOccurred(QStringLiteral("Не удалось отправить UDP-сообщение. Проверьте сеть и длину текста (до 1400 байт на пакет)."));
        return false;
    }
    emit messageSent(text);
    return true;
}

// Разбирает протокол одного пакета за раз; свои и неизвестные сообщения пропускает.
void ProjectUdpSync::readPending(QUdpSocket &socket)
{
    while (socket.hasPendingDatagrams()) {
        const qint64 size = socket.pendingDatagramSize();
        const QNetworkDatagram datagram = socket.receiveDatagram(PACKET_LIMIT);
        if (!datagram.isValid() || size > PACKET_LIMIT) continue;
        const QJsonObject packet = QJsonDocument::fromJson(datagram.data()).object();
        if (packet.value(QStringLiteral("protocol")).toString() != PROTOCOL_VERSION) continue;
        const QString instance = packet.value(QStringLiteral("instance")).toString();
        if (instance == m_instanceId || QUuid(instance).isNull()) continue;
        const auto address = datagram.senderAddress();
        const int senderPort = datagram.senderPort();
        if (senderPort <= 0 || senderPort > MAX_PORT ||
            address.protocol() != QAbstractSocket::IPv4Protocol) continue;
        const auto port = static_cast<quint16>(senderPort);
        const QString key = address.toString() + QLatin1Char(':') + QString::number(port);
        const QString type = packet.value(QStringLiteral("type")).toString();
        if (type == QStringLiteral("hello") || type == QStringLiteral("hello-reply")) {
            if (!m_peers.contains(key) && m_peers.size() < 128) {
                m_peers.insert(key);
                emit peerDiscovered(address, port);
            }
            if (type == QStringLiteral("hello")) sendPacket(address, port, QStringLiteral("hello-reply"));
        } else if (type == QStringLiteral("bye")) {
            if (m_peers.remove(key)) emit peerLeft(address, port);
        } else if (type == QStringLiteral("message") && &socket == &m_chat) {
            const QString text = packet.value(QStringLiteral("text")).toString();
            if (!text.trimmed().isEmpty())
                emit messageReceived(text);
        }
    }
}
