#include "ratesclient.h"
#include <cmath>

QString dataPath(const QString &name) {
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QDir().mkpath(dir.absolutePath());
    return dir.filePath(name);
}
bool Rates::reload(const QByteArray &json, QString &error) {
    auto o=QJsonDocument::fromJson(json).object();
    const auto table=o.value("rates").toObject();
    Rates result;
    result.base=o.value("base_code").toString();
    result.updated=QDateTime::fromSecsSinceEpoch(o.value("time_last_update_unix").toInteger(), QTimeZone::UTC);
    result.fetched=QDateTime::fromString(o.value("fetchedAt").toString(),Qt::ISODateWithMs);
    static const QRegularExpression code("^[A-Z]{3}$");
    if (o.value("result").toString()!="success" || !code.match(result.base).hasMatch() ||
        !o.value("time_last_update_unix").isDouble() || !result.updated.isValid() ||
        !result.fetched.isValid() || result.age()<0) {
        error="Неверный формат курсов или время получения"; return false;
    }
    for (auto it=table.begin();it!=table.end();++it) {
        const double value=it.value().toDouble();
        if (code.match(it.key()).hasMatch() && std::isfinite(value) && value>0)
            result.values.insert(it.key(),value);
    }
    if (result.values.size()<2 || result.values.value(result.base)!=1.0) {
        error="Нет корректной таблицы курсов"; return false;
    }
    *this=result;
    return true;
}
bool cachedRates(Rates &rates, QString &error) {
    QFile f(dataPath("rates-cache.json"));
    if (!f.open(QIODevice::ReadOnly)) { error=f.errorString(); return false; }
    const auto bytes=f.readAll();
    if (QJsonDocument::fromJson(bytes).object().value("formatVersion").toInt()!=1) {
        error="Неверная версия кэша"; return false;
    }
    return rates.reload(bytes,error);
}
static QByteArray stamp(QJsonObject json) {
    json["fetchedAt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    json["formatVersion"]=1;
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}
Rates demoRates() {
    const auto raw=QJsonDocument::fromJson(R"({"result":"success","base_code":"USD","time_last_update_unix":1700000000,"rates":{"USD":1,"RUB":92.4,"EUR":0.92,"CNY":7.18,"GBP":0.79}})").object();
    Rates result; QString error;
    result.reload(stamp(raw),error);
    return result;
}
void requestRates(QNetworkAccessManager &manager, QObject *context,
                  std::function<void(Rates,QString)> complete) {
    QNetworkRequest req(QUrl("https://open.er-api.com/v6/latest/USD"));
    req.setTransferTimeout(8000);
    qInfo().noquote()<<"[GET]"<<req.url().toString();
    auto *reply=manager.get(req);
    QObject::connect(reply,&QNetworkReply::finished,context,[reply,complete]{
        Rates rates; QString error;
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto raw=reply->readAll();
        qInfo()<<"[HTTP]"<<status<<raw.size()<<"байт";
        if (reply->error()!=QNetworkReply::NoError || status!=200)
            error=QString("HTTP %1: %2").arg(status).arg(reply->errorString());
        else {
            const auto body=stamp(QJsonDocument::fromJson(raw).object());
            if (rates.reload(body,error)) {
                QSaveFile cache(dataPath("rates-cache.json"));
                if (cache.open(QIODevice::WriteOnly) && cache.write(body)==body.size() && cache.commit())
                    qInfo()<<"[CACHE] сохранено"<<body.size()<<"байт";
                else qWarning().noquote()<<"[CACHE]"<<cache.errorString();
            }
        }
        reply->deleteLater();
        complete(rates,error);
    });
}
