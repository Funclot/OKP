#pragma once

#include <QSqlTableModel>

class Rates;

// Редактирует SQLite напрямую: поиск, сортировка и пакетное сохранение.
class RateTableModel : public QSqlTableModel {
public:
    explicit RateTableModel(Rates &rates, QObject *parent = nullptr);
    enum class Source { All, Bank, JsonApi, Manual, Other };
    bool setSearch(const QString &text);
    bool setSource(Source source);
    void sort(int column, Qt::SortOrder order) override;
    bool addRate();
    bool saveChanges(QString &error);
private:
    bool applyFilters();
    QString m_search;
    Source m_source = Source::All;
};
