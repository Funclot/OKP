#include "ratetable.h"
#include "projectdata.h"
#include "rates.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QTableView>
#include <QVBoxLayout>

// Окно SQLite применяет фильтры и сортировку только к подтверждённым данным.
namespace {
constexpr int RATE_TABLE_WIDTH = 780;
constexpr int RATE_TABLE_HEIGHT = 470;
}

// Expose SQLite records through a table model with deferred, explicit changes.
bool showRateTable(QWidget *parent, Rates &rates)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Курсы в SQLite"));
    dialog.resize(RATE_TABLE_WIDTH, RATE_TABLE_HEIGHT);
    auto *layout = new QVBoxLayout(&dialog);
    auto *search = new QLineEdit(&dialog);
    search->setPlaceholderText(QStringLiteral("Поиск по коду или дате"));
    auto *source = new QComboBox(&dialog);
    source->setAccessibleName(QStringLiteral("Фильтр по источнику"));
    source->addItems({QStringLiteral("Все источники"), QStringLiteral("Центробанк (XML)"),
                      QStringLiteral("JSON API"), QStringLiteral("Вручную"), QStringLiteral("Прочие")});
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
    table->horizontalHeader()->setSortIndicator(0, Qt::DescendingOrder);
    table->setSortingEnabled(true);
    auto *buttons = new QDialogButtonBox(&dialog);
    auto *add = buttons->addButton(QStringLiteral("Добавить"), QDialogButtonBox::ActionRole);
    auto *remove = buttons->addButton(QStringLiteral("Удалить"), QDialogButtonBox::ActionRole);
    auto *save = buttons->addButton(QStringLiteral("Сохранить"), QDialogButtonBox::ActionRole);
    auto *undo = buttons->addButton(QStringLiteral("Отменить правки"), QDialogButtonBox::ActionRole);
    auto *close = buttons->addButton(QStringLiteral("Закрыть"), QDialogButtonBox::RejectRole);
    auto *help = new QLabel(QStringLiteral("Двойной щелчок редактирует ячейку. Правки вступают в силу после сохранения."), &dialog);
    help->setWordWrap(true);
    layout->addWidget(search);
    layout->addWidget(source);
    layout->addWidget(help);
    layout->addWidget(table);
    layout->addWidget(buttons);
    bool changed = false;
    auto sync = [&] {
        const bool clean = !model->isDirty();
        search->setEnabled(clean);
        source->setEnabled(clean);
        table->horizontalHeader()->setSectionsClickable(clean);
    };
    QObject::connect(source, &QComboBox::currentIndexChanged, &dialog, [&, model](int index) {
        if (!model->setSource(static_cast<RateTableModel::Source>(index)))
            QMessageBox::warning(&dialog, QStringLiteral("SQLite"), model->lastError().text());
    });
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
