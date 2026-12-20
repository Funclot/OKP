#include "currencyapi.h"
#include "platform.h"
#include "udpsync.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QNetworkProxy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

namespace {
bool seedCache(const QString &dir, const QDate &date, int ageSeconds)
{
    if (!QDir(dir).mkpath(QStringLiteral("cache"))) return false;
    QFile file(QDir(dir).filePath(QStringLiteral("cache/cbr-%1.json").arg(dateText(date))));
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QByteArray json = QJsonDocument(QJsonObject{
        {QStringLiteral("requested"), dateText(date)},
        {QStringLiteral("fetchedAt"),
            QDateTime::currentDateTimeUtc().addSecs(-ageSeconds).toString(Qt::ISODate)},
        {QStringLiteral("rates"), QJsonDocument::fromJson(
            makeJson({{date, QStringLiteral("USD"), 91.25, QStringLiteral("ЦБ РФ")}})).array()}
    }).toJson();
    return file.write(json) == json.size();
}
void configureReply(QTcpServer &server, const QByteArray &body, const QByteArray &type = "application/xml")
{
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, body, type] {
        auto *socket = server.nextPendingConnection();
        if (!socket) return;
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, body, type] {
            if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) return;
            socket->readAll();
            socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: " + type + "\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
        QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    });
}
QUrl endpoint(const QTcpServer &server)
{
    return QUrl(QStringLiteral("http://127.0.0.1:%1/rates").arg(server.serverPort()));
}
}

// Checks HTTP, UDP and logging against local fixtures.
class ServicesTest final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        // Эти тесты говорят только с локальными сокетами. Системный прокси не часть проверки.
        QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);
    }

    void udpExchangesAndReleasesPort()
    {
        QUdpSocket reservation;
        QVERIFY(reservation.bind(QHostAddress(QHostAddress::AnyIPv4), 0));
        const quint16 discovery = reservation.localPort();
        reservation.close();
        ProjectUdpSync left(nullptr, discovery), right(nullptr, discovery);
        QVERIFY(left.start(0));
        const quint16 port = left.localPort();
        QSignalSpy duplicate(&right, &ProjectUdpSync::errorOccurred);
        QVERIFY(!right.start(port));
        QCOMPARE(duplicate.size(), 1);
        QVERIFY(right.start(0));
        QSignalSpy incoming(&right, &ProjectUdpSync::messageReceived);
        QVERIFY(left.sendMessage(QHostAddress(QHostAddress::LocalHost), right.localPort(),
                                 QStringLiteral("Курс USD 91,25")));
        QTRY_COMPARE_WITH_TIMEOUT(incoming.size(), 1, 2000);
        QVERIFY(incoming.first().first().toString().contains(QStringLiteral("Курс USD 91,25")));
        left.stop();
        QVERIFY(!left.isRunning());
        QVERIFY(left.start(port));
    }
    void freshCacheCompletesAsynchronously()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto date = QDate::currentDate().addDays(-1);
        QVERIFY(seedCache(dir.path(), date, 60));
        CurrencyApiClient client(dir.path(), nullptr, QUrl(QStringLiteral("http://127.0.0.1:1")));
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetch(date);
        QCOMPARE(received.size(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 1, 2000);
        QVERIFY(received.first().at(1).toBool());
        const auto rates = qvariant_cast<QList<Rate>>(received.first().first());
        QCOMPARE(rates.size(), 1);
        QCOMPARE(rates.first().value, 91.25);
        QVERIFY(client.lastWarning().isEmpty());
    }
    void expiredCacheFallsBackAfterInvalidResponse()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto date = QDate(2025, 1, 2);
        QVERIFY(seedCache(dir.path(), date, 3601));
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost)));
        configureReply(server, "<invalid/>");
        QSignalSpy request(&server, &QTcpServer::newConnection);
        CurrencyApiClient client(dir.path(), nullptr, endpoint(server));
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetch(date);
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 1, 3000);
        QCOMPARE(request.size(), 1);
        QVERIFY(received.first().at(1).toBool());
        QVERIFY(!client.lastWarning().isEmpty());
    }
    void requestParsesAndCachesResponse()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost)));
        configureReply(server, "<ValCurs Date=\"02.01.2025\"><Valute><CharCode>JPY</CharCode>"
                               "<Nominal>100</Nominal><Value>63,2500</Value></Valute></ValCurs>");
        CurrencyApiClient client(dir.path(), nullptr, endpoint(server));
        const auto date = QDate(2025, 1, 2);
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetch(date);
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 1, 3000);
        QVERIFY(!received.first().at(1).toBool());
        QCOMPARE(qvariant_cast<QList<Rate>>(received.first().first()).first().value, 0.6325);
        QVERIFY(QFile::exists(QDir(dir.path()).filePath(QStringLiteral("cache/cbr-2025-01-02.json"))));
        client.fetch(date);
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 2, 2000);
        QVERIFY(received.last().at(1).toBool());
    }
    void dailyJsonParsesAndCachesResponse()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost)));
        configureReply(server,
            R"({"Date":"2025-01-02T11:30:00+03:00","Valute":{"JPY":{"CharCode":"JPY","Nominal":100,"Value":63.25}}})",
            "application/json");
        CurrencyApiClient client(dir.path(), nullptr, endpoint(server), endpoint(server));
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetchJson();
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 1, 3000);
        const auto rates = qvariant_cast<QList<Rate>>(received.first().first());
        QCOMPARE(rates.size(), 1);
        QCOMPARE(rates.first().date, QDate(2025, 1, 2));
        QCOMPARE(rates.first().value, 0.6325);
        QCOMPARE(rates.first().source, QStringLiteral("cbr-xml-daily.ru (JSON)"));
        QVERIFY(!received.first().at(1).toBool());
        client.fetchJson();
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 2, 2000);
        QVERIFY(received.last().at(1).toBool());
    }
    void dailyJsonRejectsInvalidNominal()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost)));
        configureReply(server,
            R"({"Date":"2025-01-02T11:30:00+03:00","Valute":{"JPY":{"CharCode":"JPY","Nominal":0,"Value":63.25}}})",
            "application/json");
        CurrencyApiClient client(dir.path(), nullptr, endpoint(server), endpoint(server));
        QSignalSpy failed(&client, &CurrencyApiClient::errorOccurred);
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetchJson();
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 3000);
        QCOMPARE(received.size(), 0);
    }
    void dailyJsonUsesPreviousWhenTomorrowIsPublished()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress(QHostAddress::LocalHost)));
        const auto today = QDate::currentDate();
        const auto body = QStringLiteral(
            R"({"Date":"%1T11:30:00+03:00","PreviousDate":"%2T11:30:00+03:00","Valute":{"JPY":{"CharCode":"JPY","Nominal":100,"Value":64,"Previous":63.25}}})")
                .arg(dateText(today.addDays(1)), dateText(today)).toUtf8();
        configureReply(server, body, "application/json");
        CurrencyApiClient client(dir.path(), nullptr, endpoint(server), endpoint(server));
        QSignalSpy received(&client, &CurrencyApiClient::ratesReceived);
        client.fetchJson();
        QTRY_COMPARE_WITH_TIMEOUT(received.size(), 1, 3000);
        const auto rates = qvariant_cast<QList<Rate>>(received.first().first());
        QCOMPARE(rates.size(), 1);
        QCOMPARE(rates.first().date, today);
        QCOMPARE(rates.first().value, 0.6325);
    }
    void loggingKeepsEachMessageOnOneLine()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        installCurrencyLogging(dir.path());
        qWarning().noquote() << QStringLiteral("первая строка\nвторая строка");
        qInstallMessageHandler(nullptr);
        QFile file(QDir(dir.path()).filePath(QStringLiteral("log.txt")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines.last().contains(QStringLiteral("[WARNING] первая строка вторая строка")));
    }
};
QTEST_GUILESS_MAIN(ServicesTest)
#include "tst_services.moc"
