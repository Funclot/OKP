#pragma once
#include "rates.h"
#include <QAbstractListModel>

class ItemModel : public QAbstractListModel {
public:
    explicit ItemModel(Rates &rates, QObject *parent);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    Rate rate(const QModelIndex &index) const;
    void reload();
private:
    Rates &m_rates;
    QList<Rate> m_rows;
};
