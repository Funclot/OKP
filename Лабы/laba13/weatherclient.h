#pragma once
#include <QtNetwork>
#include "weatherdata.h"

class WeatherClient : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    void fetch(const QString &city);
    void demo();
    static QString dataDir();
    static QJsonObject cached(const QString &city);
signals:
    void weather(const QJsonObject &data, const QString &source);
    void failed(const QString &message);
    void log(const QString &message);
private:
    QNetworkAccessManager network;
    QPointer<QNetworkReply> active;
    void cancel();
    void get(const QUrl &url, const QString &stage, std::function<void(QJsonObject)> callback);
    QJsonObject parsePlace(const QJsonObject &payload);
    void finish(const QJsonObject &place,const QJsonObject &forecast,const QString &city,bool demo);
};
