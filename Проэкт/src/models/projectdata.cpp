#include "projectdata.h"
#include "rates.h"

#include <QAbstractItemView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlRecord>
#include <QTableView>
#include <QVBoxLayout>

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

bool RateTableModel::setSearch(const QString &text)
{
    if (isDirty()) return false;
    QString needle = text.trimmed();
    needle.replace(QLatin1Char('\''), QStringLiteral("''"));
    const QString expression = needle.isEmpty() ? QString() :
        QStringLiteral("instr(lower(code), lower('%1')) > 0 OR instr(date, '%1') > 0").arg(needle);
    setFilter(expression);
    return !lastError().isValid();
}

bool RateTableModel::addRate()
{
    auto row = record();
    row.setValue(QStringLiteral("date"), dateText(QDate::currentDate()));
    row.setValue(QStringLiteral("code"), QStringLiteral(""));
    row.setValue(QStringLiteral("value"), 1.0);
    row.setValue(QStringLiteral("source"), QStringLiteral("Вручную"));
    return insertRecord(0, row);
}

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

bool showRateTable(QWidget *parent, Rates &rates)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Курсы в SQLite"));
    dialog.resize(780, 470);
    auto *layout = new QVBoxLayout(&dialog);
    auto *search = new QLineEdit(&dialog);
    search->setPlaceholderText(QStringLiteral("Поиск по коду или дате"));
    auto *table = new QTableView(&dialog);
    auto *model = new RateTableModel(rates, table);
    if (model->lastError().isValid()) {
        QMessageBox::warning(parent, QStringLiteral("SQLite"), model->lastError().text());
        return false;
    }
    table->setModel(model);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    auto *buttons = new QDialogButtonBox(&dialog);
    auto *add = buttons->addButton(QStringLiteral("Добавить"), QDialogButtonBox::ActionRole);
    auto *remove = buttons->addButton(QStringLiteral("Удалить"), QDialogButtonBox::ActionRole);
    auto *save = buttons->addButton(QStringLiteral("Сохранить"), QDialogButtonBox::ActionRole);
    auto *undo = buttons->addButton(QStringLiteral("Отменить правки"), QDialogButtonBox::ActionRole);
    auto *close = buttons->addButton(QStringLiteral("Закрыть"), QDialogButtonBox::RejectRole);
    auto *help = new QLabel(QStringLiteral("Двойной щелчок редактирует ячейку. Правки вступают в силу после сохранения."), &dialog);
    help->setWordWrap(true);
    layout->addWidget(search);
    layout->addWidget(help);
    layout->addWidget(table);
    layout->addWidget(buttons);
    bool changed = false;
    auto sync = [&] { search->setEnabled(!model->isDirty()); };
    QObject::connect(model, &QSqlTableModel::dataChanged, &dialog, sync);
    QObject::connect(search, &QLineEdit::textChanged, &dialog, [&](const QString &text) {
        if (!model->setSearch(text))
            QMessageBox::warning(&dialog, QStringLiteral("SQLite"), model->lastError().text());
    });
    QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
        if (model->addRate()) {
            const QModelIndex code = model->index(0, 1);
            table->setCurrentIndex(code);
            table->edit(code);
        } else QMessageBox::warning(&dialog, QStringLiteral("SQLite"), model->lastError().text());
        sync();
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        const QModelIndex current = table->currentIndex();
        if (!current.isValid() || QMessageBox::question(&dialog, QStringLiteral("Удаление"),
                QStringLiteral("Пометить выбранный курс на удаление?")) != QMessageBox::Yes) return;
        if (!model->removeRow(current.row()))
            QMessageBox::warning(&dialog, QStringLiteral("SQLite"), model->lastError().text());
        sync();
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        QString error;
        if (model->isDirty()) {
            if (model->saveChanges(error)) changed = true;
            else QMessageBox::warning(&dialog, QStringLiteral("SQLite"), error);
        }
        sync();
    });
    QObject::connect(undo, &QPushButton::clicked, &dialog, [&] {
        model->revertAll();
        sync();
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.exec();
    return changed;
}
