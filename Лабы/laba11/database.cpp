#include "database.h"
#include <QDebug>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

QSqlDatabase Database::connection() const { return QSqlDatabase::database("phonebook", false); }

Database::~Database()
{
    if (!registered) return;
    connection().close();
    QSqlDatabase::removeDatabase("phonebook");
    qInfo() << "[DB] Соединение закрыто";
}

bool Database::open(QString &error)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        error = "Не удалось создать каталог данных";
        return false;
    }
    path = QDir(folder).filePath("phonebook.db");
    auto db = QSqlDatabase::addDatabase("QSQLITE", "phonebook");
    registered = true;
    db.setDatabaseName(path);
    if (!db.open()) { error = db.lastError().text(); return false; }
    QSqlQuery query(db);
    if (!query.exec("CREATE TABLE IF NOT EXISTS contacts ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL,"
                    "phone TEXT NOT NULL UNIQUE, email TEXT, grp TEXT)") ||
        !query.exec("CREATE TABLE IF NOT EXISTS settings (key TEXT PRIMARY KEY)")) {
        error = query.lastError().text();
        return false;
    }
    if (!query.exec("SELECT key FROM settings WHERE key='seeded'")) {
        error = query.lastError().text();
        return false;
    }
    const bool seeded = query.next();
    query.finish();
    if (seeded) return true;
    if (!db.transaction()) { error = db.lastError().text(); return false; }
    if ((count() == 0 &&
         (!insert({"Анна Иванова","+79000000001","anna@example.com","Работа"},error) ||
          !insert({"Пётр Смирнов","+79000000002","petr@example.com","Друзья"},error) ||
          !insert({"Ольга Соколова","+79000000003","olga@example.com","Семья"},error) ||
          !insert({"Иван Попов","+79000000004","ivan@example.com","Работа"},error) ||
          !insert({"Мария Волкова","+79000000005","maria@example.com","Друзья"},error))) ||
        !query.exec("INSERT INTO settings (key) VALUES ('seeded')")) {
        if (error.isEmpty()) error = query.lastError().text();
        db.rollback();
        return false;
    }
    if (db.commit()) return true;
    error = db.lastError().text();
    db.rollback();
    return false;
}

bool Database::insert(const Contact &contact, QString &error)
{
    QSqlQuery query(connection());
    if (!query.prepare("INSERT INTO contacts (name, phone, email, grp) VALUES (?, ?, ?, ?)")) {
        error = query.lastError().text();
        return false;
    }
    query.addBindValue(contact.name);
    query.addBindValue(contact.phone);
    query.addBindValue(contact.email);
    query.addBindValue(contact.group);
    if (query.exec()) {
        qInfo() << "[INSERT] id:" << query.lastInsertId().toInt();
        return true;
    }
    error = query.lastError().text();
    if (error.contains("UNIQUE", Qt::CaseInsensitive))
        error = "Такой телефон уже есть: " + contact.phone;
    return false;
}

bool Database::bulkInsert(const QList<Contact> &contacts, QString &error)
{
    auto db = connection();
    if (!db.transaction()) { error = db.lastError().text(); return false; }
    for (const auto &contact : contacts) {
        if (!insert(contact, error)) { db.rollback(); return false; }
    }
    if (db.commit()) return true;
    error = db.lastError().text();
    db.rollback();
    return false;
}

int Database::count() const
{
    QSqlQuery query(connection());
    return query.exec("SELECT COUNT(*) FROM contacts") && query.next()
        ? query.value(0).toInt() : -1;
}

QString Database::firstPhone() const
{
    QSqlQuery query(connection());
    if (query.exec("SELECT phone FROM contacts ORDER BY id LIMIT 1") && query.next())
        return query.value(0).toString();
    return {};
}

QStringList Database::groups() const
{
    QSqlQuery query(connection());
    QStringList list;
    if (query.exec("SELECT DISTINCT grp FROM contacts WHERE grp <> '' ORDER BY grp"))
        while (query.next()) list << query.value(0).toString();
    return list;
}
