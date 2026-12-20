#include "projectdata.h"
#include "rates.h"

#include <QSqlError>
#include <QSqlRecord>

RateTableModel::RateTableModel(Rates &rates, QObject *parent)
    : QSqlTableModel(parent, rates.database())
{
    setTable(QStringLiteral("rates"));
    setEditStrategy(OnManualSubmit);
    setSort(0, Qt::DescendingOrder);
    setHeaderData(0, Qt::Horizontal, QStringLiteral("Дата (ГГГГ-ММ-ДД)"));
    setHeaderData(1, Qt::Horizontal, QStringLiteral("Код"));
    setHeaderData(2, Qt::Horizontal, QStringLiteral("Руб. за 1 ед."));
    setHeaderData(3, Qt::Horizontal, QStringLiteral("Источник"));
    select();
}

// Не перестраиваем выборку, пока пользователь редактирует строки.
bool RateTableModel::setSearch(const QString &text)
{
    if (isDirty()) return false;
    m_search = text.trimmed();
    return applyFilters();
}

// Apply the source filter together with the existing search, preserving pending edits.
bool RateTableModel::setSource(Source source)
{
    if (isDirty()) return false;
    m_source = source;
    return applyFilters();
}

// Смена порядка перечитывает модель; незавершённые правки не теряем.
void RateTableModel::sort(int column, Qt::SortOrder order)
{
    if (!isDirty()) QSqlTableModel::sort(column, order);
}

bool RateTableModel::applyFilters()
{
    QStringList clauses;
    if (!m_search.isEmpty()) {
        QString needle = m_search;
        // Имя столбца фиксировано; кавычка в поиске остаётся символом, а не SQL.
        needle.replace(QLatin1Char('\''), QStringLiteral("''"));
        clauses << QStringLiteral("(instr(lower(code), lower('%1')) > 0 OR instr(date, '%1') > 0)").arg(needle);
    }
    switch (m_source) {
    case Source::All: break;
    case Source::Bank: clauses << QStringLiteral("source = 'ЦБ РФ'"); break;
    case Source::JsonApi: clauses << QStringLiteral("source = 'cbr-xml-daily.ru (JSON)'"); break;
    case Source::Manual: clauses << QStringLiteral("source = 'Вручную'"); break;
    case Source::Other: clauses << QStringLiteral("source NOT IN ('ЦБ РФ','cbr-xml-daily.ru (JSON)','Вручную')"); break;
    }
    setFilter(clauses.join(QStringLiteral(" AND ")));
    return !lastError().isValid();
}

// Initialize a newly inserted record with valid defaults.
bool RateTableModel::addRate()
{
    auto row = record();
    row.setValue(QStringLiteral("date"), dateText(QDate::currentDate()));
    row.setValue(QStringLiteral("code"), QStringLiteral(""));
    row.setValue(QStringLiteral("value"), 1.0);
    row.setValue(QStringLiteral("source"), QStringLiteral("Вручную"));
    return insertRecord(0, row);
}

// Проверяем изменённые строки перед SQLite; отказ любого шага откатывает пакет.
bool RateTableModel::saveChanges(QString &error)
{
    error.clear();
    if (!isDirty()) return true;
    for (int i = 0; i < rowCount(); ++i) {
        const auto row = record(i);
        bool changed = false;
        for (int c = 0; c < columnCount(); ++c) changed |= isDirty(index(i, c));
        if (!changed) continue;
        const QString code = row.value(1).toString().trimmed().toUpper();
        const QString source = row.value(3).toString().trimmed();
        const Rate rate{ QDate::fromString(row.value(0).toString(), Qt::ISODate),
            code, row.value(2).toDouble(), source };
        if (!valid(rate) || source.isEmpty()) {
            error = QStringLiteral("Строка %1: проверьте дату, трёхбуквенный код, курс и источник.").arg(i + 1);
            return false;
        }
        if (row.value(1).toString() != code) setData(index(i, 1), code);
        if (row.value(3).toString() != source) setData(index(i, 3), source);
    }
    auto db = database();
    if (!db.transaction()) {
        error = db.lastError().text();
        return false;
    }
    if (!submitAll()) {
        error = lastError().text();
        db.rollback();
        revertAll();
        select();
        return false;
    }
    if (db.commit()) return true;
    error = db.lastError().text();
    db.rollback();
    select();
    return false;
}
