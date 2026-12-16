#pragma once
#include <QList>
#include <QSqlDatabase>
#include <QStringList>

struct Contact { QString name, phone, email, group; };

class Database
{
    Q_DISABLE_COPY(Database)
public:
    Database() = default;
    ~Database();
    bool open(QString &error);
    bool insert(const Contact &contact, QString &error);
    bool bulkInsert(const QList<Contact> &contacts, QString &error);
    int count() const;
    QString firstPhone() const;
    QStringList groups() const;
    QSqlDatabase connection() const;
    QString path;
private:
    bool registered = false;
};
