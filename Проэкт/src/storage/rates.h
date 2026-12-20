#pragma once
#include <QDate>
#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <functional>

// Одна котировка: цена единицы валюты в рублях на указанную дату.
struct Rate {
    QDate date;
    QString code;
    double value = 0;
    QString source;
};

// Хранилище курсов: одна строка на дату и код валюты.
class Rates {
public:
    Rates() = default;
    ~Rates();
    Rates(const Rates &) = delete;
    Rates &operator=(const Rates &) = delete;
    bool open(const QString &path);
    bool archiveDemo();
    bool put(const Rate &rate);
    bool save(const QList<Rate> &rates, const std::function<bool()> &cancelled = {});
    bool clear();
    bool erase(const Rate &rate);
    bool edit(const Rate &old, const Rate &rate);
    bool exists(const Rate &rate) const;
    Rate latest(const QString &code, const QDate &date) const;
    QList<Rate> list(const QString &code = QString(), int limit = 0) const;
    QString error() const { return m_error; }
    QSqlDatabase database() const { return m_db; }

private:
    QSqlDatabase m_db;
    mutable QString m_error;
};

bool valid(const Rate &rate);
QString dateText(const QDate &date);
QList<Rate> demoRates();
QList<Rate> readCbr(const QByteArray &data);
QByteArray makeJson(const QList<Rate> &rates);
bool readJson(const QByteArray &data, QList<Rate> &rates, bool keepSource = false);
QByteArray makeXml(const QList<Rate> &rates);
bool readXml(const QByteArray &data, QList<Rate> &rates, bool keepSource = false);
