#include "currencyservices.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSysInfo>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUuid>
#include <QUrlQuery>
#include <cstdio>

#if defined(Q_OS_LINUX) && defined(CURRENCY_HAS_DBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

namespace {
constexpr int PacketLimit = 1400;
constexpr int CacheLimit = 1024 * 1024;
constexpr int LifetimeSeconds = 3600;
const QString Protocol = QStringLiteral("currency-v1");
const QString JsonSourceName = QStringLiteral("cbr-xml-daily.ru (JSON)");

QList<Rate> parseDailyJson(const QByteArray &body, const QDate &requested)
{
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return {};
    const auto root = doc.object();
    const auto effective = QDateTime::fromString(root.value(QStringLiteral("Date")).toString(), Qt::ISODate);
    if (!effective.isValid()) return {};
    const bool usePrevious = effective.date() > requested;
    const QDate date = usePrevious
        ? QDateTime::fromString(root.value(QStringLiteral("PreviousDate")).toString(), Qt::ISODate).date()
        : effective.date();
    if (!date.isValid() || date > requested || (usePrevious && date >= effective.date())) return {};
    const auto collection = root.value(QStringLiteral("Valute")).toObject();
    QList<Rate> rates;
    for (auto item = collection.constBegin(); item != collection.constEnd(); ++item) {
        const auto row = item.value().toObject();
        const int nominal = row.value(QStringLiteral("Nominal")).toInt();
        const auto quote = row.value(usePrevious ? QStringLiteral("Previous") : QStringLiteral("Value"));
        const QString code = row.value(QStringLiteral("CharCode")).toString();
        if (nominal <= 0 || !quote.isDouble() || code != item.key()) return {};
        const Rate rate{date, code, quote.toDouble() / nominal, JsonSourceName};
        if (!valid(rate)) return {};
        rates.append(rate);
    }
    return rates;
}

struct LogState {
    QMutex mutex;
    QString path;
};
LogState &logState()
{
    static LogState state;
    return state;
}
QString cleanLogText(QString text)
{
    text.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]+")), QStringLiteral(" "));
    return text.left(4096);
}
void logMessage(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    const char *level = "INFO";
    switch (type) {
    case QtDebugMsg: level = "DEBUG"; break;
    case QtInfoMsg: break;
    case QtWarningMsg: level = "WARNING"; break;
    case QtCriticalMsg: level = "CRITICAL"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    const QByteArray line = (QStringLiteral("[%1] [%2] %3\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
             QString::fromLatin1(level), cleanLogText(message))).toUtf8();
    LogState &state = logState();
    QMutexLocker lock(&state.mutex);
    QFile file(state.path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append)) file.write(line);
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
    std::fflush(stderr);
}
}

ProjectUdpSync::ProjectUdpSync(QObject *parent, quint16 discoveryPort)
    : QObject(parent), m_discoveryPort(discoveryPort),
      m_instanceId(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    connect(&m_chat, &QUdpSocket::readyRead, this, [this] { readPending(m_chat); });
    connect(&m_discovery, &QUdpSocket::readyRead, this, [this] { readPending(m_discovery); });
}

ProjectUdpSync::~ProjectUdpSync()
{
    stop();
}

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

bool ProjectUdpSync::sendPacket(const QHostAddress &address, quint16 port,
                                const QString &type, const QString &text)
{
    if (!isRunning() || !port || address.protocol() != QAbstractSocket::IPv4Protocol) return false;
    const QByteArray packet = QJsonDocument(QJsonObject{
        {QStringLiteral("protocol"), Protocol}, {QStringLiteral("instance"), m_instanceId},
        {QStringLiteral("type"), type}, {QStringLiteral("text"), text}
    }).toJson(QJsonDocument::Compact);
    return packet.size() <= PacketLimit && m_chat.writeDatagram(packet, address, port) == packet.size();
}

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

void ProjectUdpSync::readPending(QUdpSocket &socket)
{
    while (socket.hasPendingDatagrams()) {
        const qint64 size = socket.pendingDatagramSize();
        const QNetworkDatagram datagram = socket.receiveDatagram(PacketLimit);
        if (!datagram.isValid() || size > PacketLimit) continue;
        const QJsonObject packet = QJsonDocument::fromJson(datagram.data()).object();
        if (packet.value(QStringLiteral("protocol")).toString() != Protocol) continue;
        const QString instance = packet.value(QStringLiteral("instance")).toString();
        if (instance == m_instanceId || QUuid(instance).isNull()) continue;
        const auto address = datagram.senderAddress();
        const int senderPort = datagram.senderPort();
        if (senderPort <= 0 || senderPort > 65535 ||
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

CurrencyApiClient::CurrencyApiClient(const QString &appData, QObject *parent, const QUrl &endpoint,
                                     const QUrl &jsonEndpoint)
    : QObject(parent), m_appData(appData), m_endpoint(endpoint), m_jsonEndpoint(jsonEndpoint)
{
}

bool CurrencyApiClient::Cache::fresh(const QDateTime &now) const
{
    if (rates.isEmpty() || !fetched.isValid()) return false;
    const qint64 age = fetched.secsTo(now);
    return age >= 0 && age < LifetimeSeconds;
}

QString CurrencyApiClient::cachePath(const QDate &date, bool jsonSource) const
{
    return QDir(m_appData).filePath((jsonSource ? QStringLiteral("cache/cbr-json-%1.json")
                                               : QStringLiteral("cache/cbr-%1.json")).arg(dateText(date)));
}

CurrencyApiClient::Cache CurrencyApiClient::readCache(const QDate &date, bool jsonSource) const
{
    QFile file(cachePath(date, jsonSource));
    if (!file.open(QIODevice::ReadOnly) || file.size() > CacheLimit) return {};
    const auto json = QJsonDocument::fromJson(file.readAll()).object();
    if (json.value(QStringLiteral("requested")).toString() != dateText(date)) return {};
    Cache cache;
    cache.fetched = QDateTime::fromString(json.value(QStringLiteral("fetchedAt")).toString(), Qt::ISODate);
    if (!cache.fetched.isValid() || !json.value(QStringLiteral("rates")).isArray() ||
            !readJson(QJsonDocument(json.value(QStringLiteral("rates")).toArray()).toJson(),
                      cache.rates, true)) return {};
    return cache;
}

CurrencyApiClient::Cache CurrencyApiClient::latestCache(bool jsonSource) const
{
    const QDir dir(QDir(m_appData).filePath(QStringLiteral("cache")));
    const QString prefix = jsonSource ? QStringLiteral("cbr-json-") : QStringLiteral("cbr-");
    Cache latest;
    for (const auto &name : dir.entryList({prefix + QStringLiteral("*.json")}, QDir::Files, QDir::Time)) {
        const QDate date = QDate::fromString(name.mid(prefix.size(), 10), Qt::ISODate);
        if (!date.isValid() || name != prefix + dateText(date) + QStringLiteral(".json")) continue;
        const Cache candidate = readCache(date, jsonSource);
        if (!candidate.rates.isEmpty() && (!latest.fetched.isValid() || candidate.fetched > latest.fetched))
            latest = candidate;
    }
    return latest;
}

bool CurrencyApiClient::writeCache(const QDate &date, const QList<Rate> &rates, bool jsonSource)
{
    if (!QDir(m_appData).mkpath(QStringLiteral("cache"))) return false;
    const QByteArray data = QJsonDocument(QJsonObject{
        {QStringLiteral("requested"), dateText(date)},
        {QStringLiteral("fetchedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {QStringLiteral("rates"), QJsonDocument::fromJson(makeJson(rates)).array()}
    }).toJson();
    QSaveFile file(cachePath(date, jsonSource));
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

void CurrencyApiClient::fetch(const QDate &date)
{
    fetchFrom(date, false);
}

void CurrencyApiClient::fetchJson()
{
    fetchFrom(QDate::currentDate(), true);
}

void CurrencyApiClient::fetchFrom(const QDate &date, bool jsonSource)
{
    if (m_busy) return;
    m_busy = true;
    m_lastWarning.clear();
    if (!date.isValid() || date > QDate::currentDate()) {
        QTimer::singleShot(0, this, [this] {
            m_busy = false;
            emit errorOccurred(QStringLiteral("Укажите корректную дату не позднее сегодняшней."));
        });
        return;
    }
    const auto cache = readCache(date, jsonSource);
    if (cache.fresh(QDateTime::currentDateTimeUtc())) {
        QTimer::singleShot(0, this, [this, cache] {
            m_busy = false;
            emit ratesReceived(cache.rates, true);
        });
        return;
    }
    auto url = jsonSource ? m_jsonEndpoint : m_endpoint;
    if (!jsonSource) {
        QUrlQuery query(url);
        query.addQueryItem(QStringLiteral("date_req"), date.toString(QStringLiteral("dd/MM/yyyy")));
        url.setQuery(query);
    }
    QNetworkRequest request(url);
    request.setTransferTimeout(8000);
    request.setRawHeader("Accept", jsonSource ? "application/json" : "application/xml, text/xml");
    auto *reply = m_network.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 total) {
        if (received > CacheLimit || total > CacheLimit) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, date, cache, jsonSource] {
        reply->deleteLater();
        m_busy = false;
        QString error;
        QList<Rate> rates;
        if (reply->error() != QNetworkReply::NoError) error = reply->errorString();
        else {
            const auto body = reply->readAll();
            if (body.size() <= CacheLimit) rates = jsonSource ? parseDailyJson(body, date) : readCbr(body);
            if (rates.isEmpty()) error = jsonSource
                ? QStringLiteral("JSON-сервис вернул неверные данные или недоступную дату.")
                : QStringLiteral("ЦБ вернул неверный или пустой ответ.");
        }
        if (!error.isEmpty()) {
            Cache fallback = cache.rates.isEmpty() ? latestCache(jsonSource) : cache;
            if (fallback.rates.isEmpty()) { emit errorOccurred(error); return; }
            m_lastWarning = QStringLiteral("%1 Показаны сохранённые курсы на %2.")
                .arg(error, dateText(fallback.rates.first().date));
            qWarning().noquote() << m_lastWarning;
            emit ratesReceived(fallback.rates, true);
            return;
        }
        if (!writeCache(date, rates, jsonSource)) {
            m_lastWarning = QStringLiteral("Не удалось записать кэш курсов.");
            qWarning().noquote() << m_lastWarning;
        }
        emit ratesReceived(rates, false);
    });
}

void installCurrencyLogging(const QString &appData)
{
    {
        auto &state = logState();
        QMutexLocker lock(&state.mutex);
        state.path = QDir(appData).filePath(QStringLiteral("log.txt"));
    }
    qInstallMessageHandler(logMessage);
    qInfo().noquote() << QStringLiteral("Журнал:") << QDir(appData).filePath(QStringLiteral("log.txt"));
}

QString currencyPlatformSummary(const QString &appData)
{
    return QStringLiteral("ОС: %1\nКаталог данных: %2\nРазделитель пути: %3\nФайлы обмена и журнал: UTF-8")
        .arg(QSysInfo::prettyProductName(), QDir::toNativeSeparators(appData), QString(QDir::separator()));
}

bool currencyNotify(const QString &title, const QString &message, QSystemTrayIcon *tray)
{
#if defined(Q_OS_WIN)
    if (tray && QSystemTrayIcon::isSystemTrayAvailable() && QSystemTrayIcon::supportsMessages()) {
        tray->show();
        tray->showMessage(title, message, QSystemTrayIcon::Information);
        return true;
    }
#elif defined(Q_OS_LINUX) && defined(CURRENCY_HAS_DBUS)
    Q_UNUSED(tray);
    const auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        QDBusInterface service(QStringLiteral("org.freedesktop.Notifications"),
             QStringLiteral("/org/freedesktop/Notifications"),
             QStringLiteral("org.freedesktop.Notifications"), bus);
        service.setTimeout(1500);
        if (service.isValid()) {
            const QDBusReply<uint> result = service.call(QStringLiteral("Notify"),
                QCoreApplication::applicationName(), QVariant::fromValue(uint{0}), QString(),
                title, message, QStringList(), QVariantMap(), 4000);
            if (result.isValid()) return true;
        }
    }
#else
    Q_UNUSED(tray);
#endif
    qInfo().noquote() << title << ':' << message;
    return false;
}
