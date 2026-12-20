#pragma once
#include "rates.h"
#include <QAbstractListModel>
#include <QStyledItemDelegate>

// Адаптер списка: читает курсы из SQLite и сохраняет правки делегата.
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

// Рисует цветную метку и даёт простое поле для редактирования курса.
class ItemDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override;
};
