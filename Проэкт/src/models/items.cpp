#include "items.h"
#include <QLineEdit>
#include <QLocale>
#include <QPainter>

namespace {
constexpr int LIST_RATE_DIGITS = 12;
constexpr int LIST_BADGE_INSET = 5;
constexpr int LIST_BADGE_RADIUS = 2;
constexpr int LIST_TEXT_INSET = 10;
}

ItemModel::ItemModel(Rates &rates, QObject *parent) : QAbstractListModel(parent), m_rates(rates) {}

int ItemModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_rows.size(); }

Rate ItemModel::rate(const QModelIndex &index) const { return index.isValid() ? m_rows.value(index.row()) : Rate{}; }

// Expose the same database record as both display text and editable data.
QVariant ItemModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) return {};
    const auto item = rate(index);
    if (role == Qt::EditRole) return QLocale().toString(item.value, 'g', LIST_RATE_DIGITS);
    if (role == Qt::DisplayRole)
        return QStringLiteral("%1   %2   %3 руб.   %4")
            .arg(dateText(item.date), item.code, QLocale().toString(item.value, 'g', LIST_RATE_DIGITS), item.source);
    return {};
}

Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const
{
    return QAbstractListModel::flags(index) | (index.isValid() ? Qt::ItemIsEditable : Qt::NoItemFlags);
}

// Сначала проверяет ввод и SQLite, только потом меняет строку модели.
bool ItemModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= m_rows.size()
            || role != Qt::EditRole) return false;
    bool ok = false;
    auto item = m_rows.at(index.row());
    item.value = QLocale().toDouble(value.toString(), &ok);
    if (!ok) item.value = value.toString().toDouble(&ok);
    if (!ok || !valid(item)) return false;
    item.source = QStringLiteral("Вручную");
    if (!m_rates.put(item)) return false;
    m_rows[index.row()] = item;
    emit dataChanged(index, index);
    return true;
}

// Reset the view around replacement of its SQLite-backed rows.
void ItemModel::reload()
{
    beginResetModel();
    m_rows = m_rates.list();
    endResetModel();
}

// Сохраняет настройки QPainter, чтобы метка не влияла на соседние строки.
void ItemDelegate::paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const
{
    p->save();
    auto adjusted = opt;
    adjusted.rect.adjust(LIST_TEXT_INSET, 0, 0, 0);
    QStyledItemDelegate::paint(p, adjusted, idx);
    p->setPen(Qt::NoPen);
    p->setBrush(opt.palette.highlight());
    p->drawEllipse(QPoint(opt.rect.left() + LIST_BADGE_INSET, opt.rect.center().y()), LIST_BADGE_RADIUS, LIST_BADGE_RADIUS);
    p->restore();
}

QWidget *ItemDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const
{
    return new QLineEdit(parent);
}

// Initialize the editor with the underlying currency value, not its display label.
void ItemDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    if (auto *line = qobject_cast<QLineEdit *>(editor)) line->setText(index.data(Qt::EditRole).toString());
}

// Pass the entered value through the model's validation and persistence.
void ItemDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
    if (auto *line = qobject_cast<QLineEdit *>(editor); model && line)
        model->setData(index, line->text(), Qt::EditRole);
}
