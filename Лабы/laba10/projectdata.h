#pragma once
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace ProjectData {
inline bool save(const QString &path, const QString &folder, const QStringList &items, QString &message) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        message = "Не удалось создать каталог данных.";
        return false;
    }
    QSaveFile file(path);
    QJsonObject data{{"formatVersion", 1}, {"lastDirectory", folder}, {"items", QJsonArray::fromStringList(items)}};
    QByteArray bytes = QJsonDocument(data).toJson();
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) return true;
    message = file.errorString();
    return false;
}

inline bool load(const QString &path, QString &folder, QStringList &items, QString &message) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { message = file.errorString(); return false; }
    QJsonParseError parse;
    auto doc = QJsonDocument::fromJson(file.readAll(), &parse);
    auto data = doc.object();
    if (parse.error != QJsonParseError::NoError || !doc.isObject() ||
        data.value("formatVersion").toInt() != 1 || !data.value("items").isArray()) {
        message = "Некорректный JSON или версия файла."; return false;
    }
    QStringList list;
    for (const auto &item : data.value("items").toArray()) {
        if (!item.isString()) { message = "Неверный элемент проекта."; return false; }
        list << item.toString();
    }
    items = list;
    folder = data.value("lastDirectory").toString();
    return true;
}
}
