#pragma once
#include <QtCore>
#include <QtNetwork>
#include <functional>

struct Rates {
    QString base;
    QDateTime updated, fetched;
    QMap<QString,double> values;
    qint64 age() const { return fetched.secsTo(QDateTime::currentDateTimeUtc()); }
    bool fresh() const { return age()>=0 && age()<=3600; }
    bool reload(const QByteArray &json, QString &error);
};
QString dataPath(const QString &name);
bool cachedRates(Rates &rates, QString &error);
Rates demoRates();
void requestRates(QNetworkAccessManager &manager, QObject *context,
                  std::function<void(Rates,QString)> complete);
