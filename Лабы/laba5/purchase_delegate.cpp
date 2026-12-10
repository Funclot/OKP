#include "purchase_delegate.h"

#include <QDebug>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QStyle>

PurchaseDelegate::PurchaseDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
    qDebug() << "[DELEGATE] PurchaseDelegate";
}

QWidget *PurchaseDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                        const QModelIndex &) const
{
    qDebug() << "[EDITOR] createEditor";
    return new QLineEdit(parent);
}

void PurchaseDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *line = qobject_cast<QLineEdit *>(editor);
    if (line) {
        line->setText(index.data(Qt::EditRole).toString());
        qDebug() << "[EDITOR] setEditorData:" << line->text();
    }
}

void PurchaseDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                    const QModelIndex &index) const
{
    auto *line = qobject_cast<QLineEdit *>(editor);
    if (line) {
        model->setData(index, line->text(), Qt::EditRole);
        qDebug() << "[EDITOR] setModelData:" << line->text();
    }
}

void PurchaseDelegate::updateEditorGeometry(QWidget *editor,
                                             const QStyleOptionViewItem &option,
                                             const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}

void PurchaseDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    if (selected)
        painter->fillRect(option.rect, option.palette.brush(QPalette::Highlight));

    QStyleOptionViewItem textOption(option);
    textOption.rect.adjust(18, 0, 0, 0);
    QStyledItemDelegate::paint(painter, textOption, index);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(selected ? option.palette.color(QPalette::HighlightedText)
                               : QColor(36, 140, 80));
    painter->drawEllipse(QPoint(option.rect.left() + 9, option.rect.center().y()), 3, 3);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(selected ? option.palette.color(QPalette::HighlightedText)
                             : option.palette.color(QPalette::Mid));
    painter->drawRect(option.rect.adjusted(0, 0, -1, -1));
    painter->restore();
    qDebug() << "[PAINT] row:" << index.row();
}

QSize PurchaseDelegate::sizeHint(const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(qMax(size.height(), 28));
    return size;
}
