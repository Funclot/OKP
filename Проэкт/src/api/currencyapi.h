#pragma once
#include "rates.h"
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

// Асинхронно загружает курсы, проверяет ответ и ведёт локальный кэш.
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
    // Файл кэша содержит отметку времени и единую структуру курсов.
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
