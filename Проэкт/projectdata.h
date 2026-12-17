#pragma once

#include <QSqlTableModel>

class Rates;
class QWidget;

class RateTableModel : public QSqlTableModel {
public:
    explicit RateTableModel(Rates &rates, QObject *parent = nullptr);
    bool setSearch(const QString &text);
    bool addRate();
    bool saveChanges(QString &error);
};

bool showRateTable(QWidget *parent, Rates &rates);
