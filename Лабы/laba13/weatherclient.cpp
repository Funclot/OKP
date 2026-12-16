#include "weatherclient.h"

QString WeatherClient::dataDir()
{
    auto dir=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir;
}

static QString cacheFile(const QString &city)
{
    const auto key=QCryptographicHash::hash(city.trimmed().toCaseFolded().toUtf8(),
                                          QCryptographicHash::Sha256).toHex();
    return WeatherClient::dataDir()+"/weather-"+QString::fromLatin1(key)+".json";
}

QJsonObject WeatherClient::cached(const QString &city)
{
    const auto o=readJson(cacheFile(city)).object();
    return validWeather(o) ? o : QJsonObject{};
}

void WeatherClient::cancel()
{
    if (!active) return;
    auto reply=active.data();
    active.clear();
    emit log("Предыдущий запрос отменён");
    reply->abort();
}

void WeatherClient::get(const QUrl &url,const QString &stage,std::function<void(QJsonObject)> cb)
{
    emit log("GET "+url.toString());
    QNetworkRequest request(url);
    request.setRawHeader("Accept","application/json");
    auto *r=network.get(request);
    active=r;
    auto *timer=new QTimer(r);
    timer->setSingleShot(true);
    timer->start(10000);
    connect(timer,&QTimer::timeout,r,[r](){r->setProperty("timeout",true); r->abort();});
    connect(r,&QNetworkReply::finished,this,[this,r,timer,stage,cb](){
        timer->stop();
        r->deleteLater();
        if (active!=r) return;
        active.clear();
        const int status=r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto bytes=r->readAll();
        emit log(QString("%1: HTTP %2, %3 байт").arg(stage).arg(status).arg(bytes.size()));
        if (r->property("timeout").toBool()) {
            emit failed(stage+": время ожидания истекло");
            return;
        }
        if (r->error()!=QNetworkReply::NoError || status<200 || status>=300) {
            emit failed(stage+": "+r->errorString());
            return;
        }
        QJsonParseError err;
        const auto doc=QJsonDocument::fromJson(bytes,&err);
        if (!doc.isObject()) {
            emit failed(stage+": неверный JSON ("+err.errorString()+")");
            return;
        }
        cb(doc.object());
    });
}

QJsonObject WeatherClient::parsePlace(const QJsonObject &payload)
{
    const auto items=payload.value("results").toArray();
    if (items.isEmpty()) { emit failed("Город не найден"); return {}; }
    auto p=items.first().toObject();
    if (p.value("name").toString().isEmpty() || !p.value("latitude").isDouble()
        || !p.value("longitude").isDouble()) {
        emit failed("В ответе справочника нет координат");
        return {};
    }
    emit log(QString("Найден %1: %2, %3").arg(p.value("name").toString())
             .arg(p.value("latitude").toDouble()).arg(p.value("longitude").toDouble()));
    return p;
}

void WeatherClient::finish(const QJsonObject &p,const QJsonObject &forecast,const QString &city,bool demo)
{
    auto o=forecast.value("current").toObject();
    for (const auto *key: {"name","country","admin1","latitude","longitude"}) o.insert(key,p.value(key));
    o.insert("timezone",forecast.value("timezone"));
    o.insert("received",QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    if (!validWeather(o)) { emit failed("В JSON нет обязательных полей погоды"); return; }
    emit log("JSON погоды разобран");
    if (!demo) emit log(writeJson(cacheFile(city),o) ? "Кэш сохранён" : "Не удалось записать кэш");
    emit weather(o,demo ? "демонстрация" : "сеть");
}

void WeatherClient::fetch(const QString &city)
{
    cancel();
    QUrl url("https://geocoding-api.open-meteo.com/v1/search");
    QUrlQuery query;
    query.addQueryItem("name",city);
    query.addQueryItem("language","ru");
    query.addQueryItem("count","5");
    url.setQuery(query);
    get(url,"справочник",[this,city](QJsonObject root){
        const auto p=parsePlace(root);
        if (p.isEmpty()) return;
        QUrl forecast("https://api.open-meteo.com/v1/forecast");
        QUrlQuery q;
        q.addQueryItem("latitude",QString::number(p.value("latitude").toDouble(),'f',6));
        q.addQueryItem("longitude",QString::number(p.value("longitude").toDouble(),'f',6));
        q.addQueryItem("timezone","auto");
        q.addQueryItem("wind_speed_unit","ms");
        q.addQueryItem("current","temperature_2m,relative_humidity_2m,apparent_temperature,pressure_msl,wind_speed_10m,weather_code");
        forecast.setQuery(q);
        get(forecast,"погода",[this,p,city](QJsonObject o){finish(p,o,city,false);});
    });
}

void WeatherClient::demo()
{
    cancel();
    auto p=parsePlace(QJsonDocument::fromJson(R"({"results":[{"name":"Москва","country":"Россия","admin1":"Москва","latitude":55.7522,"longitude":37.6156}]})").object());
    if (p.isEmpty()) return;
    auto f=QJsonDocument::fromJson(R"({"timezone":"Europe/Moscow","current":{"time":"2024-11-14T21:00","temperature_2m":-3.4,"relative_humidity_2m":82,"apparent_temperature":-7.1,"pressure_msl":1016.2,"wind_speed_10m":3.2,"weather_code":71}})").object();
    emit log("Разобраны два демонстрационных ответа");
    finish(p,f,{},true);
}
