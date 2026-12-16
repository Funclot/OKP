#pragma once
#include <QtCore>

inline QString weatherDescription(int c)
{
    if (c == 0) return QStringLiteral("Ясно");
    if (c <= 3) return QStringLiteral("Облачно");
    if (c <= 48) return QStringLiteral("Туман");
    if (c <= 57) return QStringLiteral("Морось");
    if (c <= 67) return QStringLiteral("Дождь");
    if (c <= 77) return QStringLiteral("Снег");
    if (c <= 82) return QStringLiteral("Ливень");
    if (c <= 86) return QStringLiteral("Снегопад");
    return QStringLiteral("Гроза");
}
inline bool validWeather(const QJsonObject &o)
{
    for (const auto *key : {"temperature_2m","relative_humidity_2m","apparent_temperature",
                            "pressure_msl","wind_speed_10m","weather_code"})
        if (!o.value(key).isDouble()) return false;
    return !o.value("name").toString().isEmpty() && !o.value("timezone").toString().isEmpty()
        && QDateTime::fromString(o.value("time").toString(),Qt::ISODate).isValid();
}
inline QJsonDocument readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll());
}
inline bool writeJson(const QString &path, const QJsonObject &o)
{
    QSaveFile f(path);
    const auto data=QJsonDocument(o).toJson();
    return f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
}
