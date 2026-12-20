#include "rates.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>

namespace {
constexpr double MIN_RATE = 0.000001;
constexpr double MAX_RATE = 10000000;
constexpr int ROUND_TRIP_DIGITS = 17;
}

QString dateText(const QDate &date) { return date.toString(Qt::ISODate); }

bool valid(const Rate &rate)
{
    static const QRegularExpression code(QStringLiteral("^[A-Z]{3}$"));
    return rate.date.isValid() && rate.date <= QDate::currentDate()
        && code.match(rate.code).hasMatch() && rate.code != QStringLiteral("RUB")
        && std::isfinite(rate.value) && rate.value >= MIN_RATE && rate.value <= MAX_RATE
        && !rate.source.trimmed().isEmpty();
}

// Release this handle before removing its named Qt SQL connection.
Rates::~Rates()
{
    if (!m_db.isValid()) return;
    const QString name = m_db.connectionName();
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(name);
}

// Создаёт собственное соединение на текущем потоке и инициализирует схему.
bool Rates::open(const QString &path)
{
    if (m_db.isValid()) {
        const QString name = m_db.connectionName();
        m_db.close();
        m_db = {};
        QSqlDatabase::removeDatabase(name);
    }
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
        QStringLiteral("rates-") + QUuid::createUuid().toString(QUuid::WithoutBraces));
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return false;
    }
    QSqlQuery query(m_db);
    const bool ok = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS rates (date TEXT NOT NULL, code TEXT NOT NULL, "
        "value REAL NOT NULL, source TEXT NOT NULL, PRIMARY KEY (date, code))"));
    if (!ok) m_error = query.lastError().text();
    return ok;
}

// Старые демокурсы сохраняем отдельно: они не попадут в расчёт или график.
bool Rates::archiveDemo()
{
    QSqlQuery query(m_db);
    const QString demo = QStringLiteral("Демо");
    query.prepare(QStringLiteral("SELECT 1 FROM rates WHERE source=? LIMIT 1"));
    query.addBindValue(demo);
    if (!query.exec()) { m_error = query.lastError().text(); return false; }
    const bool hasDemo = query.next();
    query.finish();
    if (!hasDemo) return true;
    if (!m_db.transaction()) { m_error = m_db.lastError().text(); return false; }
    bool ok = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS demo_archive (date TEXT, code TEXT, value REAL, source TEXT)"));
    if (ok) {
        query.prepare(QStringLiteral("INSERT INTO demo_archive SELECT * FROM rates WHERE source=?"));
        query.addBindValue(demo);
        ok = query.exec();
    }
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM rates WHERE source=?"));
        query.addBindValue(demo);
        ok = query.exec();
    }
    if (ok && m_db.commit()) return true;
    m_error = ok ? m_db.lastError().text() : query.lastError().text();
    m_db.rollback();
    return false;
}

// Insert or overwrite a validated rate by its date and currency key.
bool Rates::put(const Rate &rate)
{
    if (!valid(rate)) { m_error = QStringLiteral("Некорректный курс"); return false; }
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO rates VALUES (?, ?, ?, ?)"));
    query.addBindValue(dateText(rate.date));
    query.addBindValue(rate.code);
    query.addBindValue(rate.value);
    query.addBindValue(rate.source);
    const bool ok = query.exec();
    if (!ok) m_error = query.lastError().text();
    return ok;
}

// Весь импорт сохраняется как одна операция: при ошибке не остаётся половины файла.
bool Rates::save(const QList<Rate> &rates, const std::function<bool()> &cancelled)
{
    if (!m_db.transaction()) { m_error = m_db.lastError().text(); return false; }
    for (const Rate &rate : rates) {
        if (cancelled && cancelled()) {
            m_error = QStringLiteral("Импорт отменён");
            m_db.rollback();
            return false;
        }
        if (!put(rate)) { m_db.rollback(); return false; }
    }
    if (cancelled && cancelled()) {
        m_error = QStringLiteral("Импорт отменён");
        m_db.rollback();
        return false;
    }
    if (m_db.commit()) return true;
    m_error = m_db.lastError().text();
    m_db.rollback();
    return false;
}

bool Rates::clear()
{
    QSqlQuery query(m_db);
    const bool ok = query.exec(QStringLiteral("DELETE FROM rates"));
    if (!ok) m_error = query.lastError().text();
    return ok;
}

bool Rates::erase(const Rate &rate)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM rates WHERE date=? AND code=?"));
    query.addBindValue(dateText(rate.date));
    query.addBindValue(rate.code);
    const bool ok = query.exec();
    if (!ok) m_error = query.lastError().text();
    return ok;
}

// Меняет первичный ключ в одной транзакции; коллизия оставляет исходную строку.
bool Rates::edit(const Rate &old, const Rate &rate)
{
    if (!m_db.transaction()) { m_error = m_db.lastError().text(); return false; }
    QSqlQuery query(m_db);
    if (!valid(rate)) {
        m_error = QStringLiteral("Некорректный курс");
        m_db.rollback();
        return false;
    }
    query.prepare(QStringLiteral(
        "UPDATE rates SET date=?, code=?, value=?, source=? WHERE date=? AND code=?"));
    query.addBindValue(dateText(rate.date));
    query.addBindValue(rate.code);
    query.addBindValue(rate.value);
    query.addBindValue(rate.source);
    query.addBindValue(dateText(old.date));
    query.addBindValue(old.code);
    const bool ok = query.exec();
    if (ok && query.numRowsAffected() == 1 && m_db.commit()) return true;
    m_error = !ok ? query.lastError().text() : query.numRowsAffected() != 1
        ? QStringLiteral("Исходный курс не найден") : m_db.lastError().text();
    m_db.rollback();
    return false;
}

bool Rates::exists(const Rate &rate) const
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM rates WHERE date=? AND code=?"));
    query.addBindValue(dateText(rate.date));
    query.addBindValue(rate.code);
    return query.exec() && query.next();
}

static Rate row(const QSqlQuery &query)
{
    return { QDate::fromString(query.value(0).toString(), Qt::ISODate), query.value(1).toString(),
             query.value(2).toDouble(), query.value(3).toString() };
}

// Find the closest recorded quote on or before the requested date.
Rate Rates::latest(const QString &code, const QDate &date) const
{
    if (code == QStringLiteral("RUB")) return { date, code, 1, QStringLiteral("Базовая валюта") };
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT * FROM rates WHERE code=? AND date<=? ORDER BY date DESC LIMIT 1"));
    query.addBindValue(code);
    query.addBindValue(dateText(date));
    if (query.exec() && query.next()) return row(query);
    return {};
}

// Отдаёт строки в стабильном порядке: сначала свежие даты, потом код.
QList<Rate> Rates::list(const QString &code, int limit) const
{
    QSqlQuery query(m_db);
    QString sql = QStringLiteral("SELECT * FROM rates");
    if (!code.isEmpty()) sql += QStringLiteral(" WHERE code=?");
    sql += QStringLiteral(" ORDER BY date DESC, code");
    if (limit > 0) sql += QStringLiteral(" LIMIT %1").arg(limit);
    query.prepare(sql);
    if (!code.isEmpty()) query.addBindValue(code);
    QList<Rate> rates;
    if (query.exec()) while (query.next()) rates.append(row(query));
    return rates;
}

// Supply explicitly labelled sample records only to offline fixtures or tests.
QList<Rate> demoRates()
{
    const QString codes[] = { QStringLiteral("USD"), QStringLiteral("EUR"), QStringLiteral("CNY") };
    const double values[][5] = {{91.2, 92.4, 91.8, 93.0, 92.5},
                                {99.3, 100.1, 100.5, 101.2, 100.6},
                                {12.5, 12.6, 12.5, 12.8, 12.7}};
    QList<Rate> rates;
    for (int c = 0; c < 3; ++c)
        for (int day = 0; day < 5; ++day)
            rates.append({ QDate::currentDate().addDays(day - 4), codes[c],
                           values[c][day], QStringLiteral("Демо") });
    return rates;
}

// Значения API указаны за Nominal единиц. В базе всегда хранится цена одной единицы.
QList<Rate> readCbr(const QByteArray &data)
{
    QString text = QString::fromLatin1(data);
    // В ответе ЦБ может быть Windows-1251. Для расчёта нужны только ASCII-поля.
    const int declaration = text.indexOf(QStringLiteral("?>"));
    if (text.indexOf(QStringLiteral("<?xml")) >= 0 && declaration >= 0)
        text = text.mid(declaration + 2);
    QXmlStreamReader xml(text);
    QList<Rate> rates;
    if (!xml.readNextStartElement() || xml.name() != QStringLiteral("ValCurs")) return {};
    const QDate date = QDate::fromString(xml.attributes().value(QStringLiteral("Date")).toString(),
                                         QStringLiteral("dd.MM.yyyy"));
    while (xml.readNextStartElement()) {
        if (xml.name() != QStringLiteral("Valute")) { xml.skipCurrentElement(); continue; }
        QString code;
        int nominal = 0;
        double value = 0;
        while (xml.readNextStartElement()) {
            if (xml.name() == QStringLiteral("CharCode")) code = xml.readElementText().trimmed();
            else if (xml.name() == QStringLiteral("Nominal")) nominal = xml.readElementText().toInt();
            else if (xml.name() == QStringLiteral("Value"))
                value = xml.readElementText().replace(',', '.').toDouble();
            else xml.skipCurrentElement();
        }
        const Rate rate{ date, code, nominal > 0 ? value / nominal : 0, QStringLiteral("ЦБ РФ") };
        if (valid(rate)) rates.append(rate);
    }
    return xml.hasError() ? QList<Rate>{} : rates;
}

QByteArray makeJson(const QList<Rate> &rates)
{
    QJsonArray rows;
    for (const Rate &rate : rates) rows.append(QJsonObject{
        {QStringLiteral("date"), dateText(rate.date)}, {QStringLiteral("code"), rate.code},
        {QStringLiteral("value"), rate.value}, {QStringLiteral("source"), rate.source} });
    return QJsonDocument(rows).toJson();
}

// Собирает временный список: при неверном элементе прежний результат не меняется.
bool readJson(const QByteArray &data, QList<Rate> &rates, bool keepSource)
{
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray()) return false;
    QList<Rate> rows;
    for (const auto &item : doc.array()) {
        const auto value = item.toObject();
        Rate rate{ QDate::fromString(value.value(QStringLiteral("date")).toString(), Qt::ISODate),
            value.value(QStringLiteral("code")).toString(), value.value(QStringLiteral("value")).toDouble(),
            QStringLiteral("Импорт") };
        if (keepSource) rate.source = value.value(QStringLiteral("source")).toString(rate.source);
        if (!valid(rate)) return false;
        rows.append(rate);
    }
    rates = rows;
    return true;
}

QByteArray makeXml(const QList<Rate> &rates)
{
    QByteArray data;
    QXmlStreamWriter xml(&data);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement(QStringLiteral("rates"));
    xml.writeAttribute(QStringLiteral("version"), QStringLiteral("1"));
    for (const Rate &rate : rates) {
        xml.writeStartElement(QStringLiteral("rate"));
        xml.writeAttribute(QStringLiteral("date"), dateText(rate.date));
        xml.writeAttribute(QStringLiteral("code"), rate.code);
        xml.writeAttribute(QStringLiteral("value"), QString::number(rate.value, 'g', ROUND_TRIP_DIGITS));
        xml.writeAttribute(QStringLiteral("source"), rate.source);
        xml.writeEndElement();
    }
    xml.writeEndDocument();
    return data;
}

// Читает поток XML, не принимая частичный или повреждённый документ.
bool readXml(const QByteArray &data, QList<Rate> &rates, bool keepSource)
{
    QXmlStreamReader xml(data);
    QList<Rate> rows;
    if (!xml.readNextStartElement() || xml.name() != QStringLiteral("rates")
            || xml.attributes().value(QStringLiteral("version")) != QStringLiteral("1")) return false;
    while (xml.readNextStartElement()) {
        if (xml.name() != QStringLiteral("rate")) return false;
        const auto attr = xml.attributes();
        bool numeric = false;
        const double value = attr.value(QStringLiteral("value")).toDouble(&numeric);
        Rate rate{ QDate::fromString(attr.value(QStringLiteral("date")).toString(), Qt::ISODate),
            attr.value(QStringLiteral("code")).toString(), value, QStringLiteral("Импорт") };
        if (keepSource && attr.hasAttribute(QStringLiteral("source")))
            rate.source = attr.value(QStringLiteral("source")).toString();
        if (!numeric || !valid(rate) || !xml.readElementText().trimmed().isEmpty()) return false;
        rows.append(rate);
    }
    while (!xml.atEnd()) xml.readNext();
    if (xml.hasError()) return false;
    rates = rows;
    return true;
}
