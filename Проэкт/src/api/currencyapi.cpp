#include "currencyapi.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QUrlQuery>

namespace {
constexpr int CACHE_LIMIT = 1024 * 1024;
constexpr int CACHE_LIFETIME_SECONDS = 3600;
constexpr int API_TIMEOUT_MS = 8000;
const QString JSON_SOURCE_NAME = QStringLiteral("cbr-xml-daily.ru (JSON)");

// Проверяет дату и нормализует котировки к одной единице валюты.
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
        const Rate rate{date, code, quote.toDouble() / nominal, JSON_SOURCE_NAME};
        if (!valid(rate)) return {};
        rates.append(rate);
    }
    return rates;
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
    return age >= 0 && age < CACHE_LIFETIME_SECONDS;
}

// Give the XML and JSON providers independent cache files.
QString CurrencyApiClient::cachePath(const QDate &date, bool jsonSource) const
{
    return QDir(m_appData).filePath((jsonSource ? QStringLiteral("cache/cbr-json-%1.json")
                                               : QStringLiteral("cache/cbr-%1.json")).arg(dateText(date)));
}

// Читает только ограниченный корректный снимок из каталога приложения.
CurrencyApiClient::Cache CurrencyApiClient::readCache(const QDate &date, bool jsonSource) const
{
    QFile file(cachePath(date, jsonSource));
    if (!file.open(QIODevice::ReadOnly) || file.size() > CACHE_LIMIT) return {};
    const auto json = QJsonDocument::fromJson(file.readAll()).object();
    if (json.value(QStringLiteral("requested")).toString() != dateText(date)) return {};
    Cache cache;
    cache.fetched = QDateTime::fromString(json.value(QStringLiteral("fetchedAt")).toString(), Qt::ISODate);
    if (!cache.fetched.isValid() || !json.value(QStringLiteral("rates")).isArray() ||
            !readJson(QJsonDocument(json.value(QStringLiteral("rates")).toArray()).toJson(),
                      cache.rates, true)) return {};
    return cache;
}

// Подбирает самый свежий пригодный резервный снимок для источника.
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

// Replace a cached response atomically so a failed write preserves the previous response.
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

// Запрос завершается сигналом; при ошибке показываем сохранённые данные.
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
    request.setTransferTimeout(API_TIMEOUT_MS);
    request.setRawHeader("Accept", jsonSource ? "application/json" : "application/xml, text/xml");
    auto *reply = m_network.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 total) {
        if (received > CACHE_LIMIT || total > CACHE_LIMIT) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, date, cache, jsonSource] {
        reply->deleteLater();
        m_busy = false;
        QString error;
        QList<Rate> rates;
        if (reply->error() != QNetworkReply::NoError) error = reply->errorString();
        else {
            const auto body = reply->readAll();
            if (body.size() <= CACHE_LIMIT) rates = jsonSource ? parseDailyJson(body, date) : readCbr(body);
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
