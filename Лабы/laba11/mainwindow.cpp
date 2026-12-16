#include "mainwindow.h"
#include <QComboBox>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

MainWindow::MainWindow()
{
    setWindowTitle("Телефонная книга");
    resize(940, 510);
    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *layout = new QVBoxLayout(central);
    auto *filters = new QHBoxLayout;
    search = new QLineEdit;
    search->setPlaceholderText("Поиск по имени");
    group = new QComboBox;
    filters->addWidget(search);
    filters->addWidget(group);
    layout->addLayout(filters);
    table = new QTableView;
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    layout->addWidget(table, 1);
    auto *actions = new QHBoxLayout;
    auto *transactions = new QHBoxLayout;
    layout->addLayout(actions);
    layout->addLayout(transactions);
    auto button = [this](QHBoxLayout *row, const QString &label, auto action) {
        auto *control = new QPushButton(label);
        row->addWidget(control);
        connect(control, &QPushButton::clicked, this, action);
    };
    button(actions, "Добавить", [this] { add(); });
    button(actions, "Удалить", [this] { remove(); });
    button(actions, "Сохранить правки", [this] { save(); });
    button(actions, "Отменить правки", [this] {
        model->revertAll(); reload(); log("[REVERT] Правки отменены");
    });
    button(actions, "Обновить", [this] {
        if (save()) { reload(); log("[SELECT] Данные перечитаны"); }
    });
    button(transactions, "Пакетная вставка", [this] { batch(false); });
    button(transactions, "Проверка отката", [this] { batch(true); });
    button(transactions, "Ошибка схемы", [this] { schemaError(); });
    summary = new QLabel;
    journal = new QPlainTextEdit;
    journal->setReadOnly(true);
    journal->setMaximumHeight(110);
    layout->addWidget(summary);
    layout->addWidget(journal);
    QString error;
    if (!database.open(error)) { central->setEnabled(false); warn(error); return; }
    model = new QSqlTableModel(this, database.connection());
    model->setTable("contacts");
    model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    model->setSort(1, Qt::AscendingOrder);
    model->setHeaderData(1, Qt::Horizontal, "Имя");
    model->setHeaderData(2, Qt::Horizontal, "Телефон");
    model->setHeaderData(3, Qt::Horizontal, "Почта");
    model->setHeaderData(4, Qt::Horizontal, "Группа");
    table->setModel(model);
    table->hideColumn(0);
    table->setColumnWidth(1, 200);
    table->setColumnWidth(2, 145);
    table->setColumnWidth(3, 220);
    connect(model, &QSqlTableModel::dataChanged, this, [this] { status(); });
    connect(search, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(group, &QComboBox::currentIndexChanged, this, [this] { filter(); });
    reload();
    log(QString("[DB] %1 | записей: %2").arg(database.path).arg(database.count()));
}

MainWindow::~MainWindow() { table->setModel(nullptr); delete model; }

void MainWindow::log(const QString &message) { journal->appendPlainText(message); qInfo().noquote() << message; }
void MainWindow::warn(const QString &message) { log("[ERROR] " + message); QMessageBox::warning(this, "Телефонная книга", message); }
void MainWindow::status()
{
    summary->setText(QString("Всего: %1 | Показано: %2 | Несохранённые правки: %3")
                     .arg(database.count()).arg(model->rowCount()).arg(model->isDirty() ? "есть" : "нет"));
}

void MainWindow::groups()
{
    const QSignalBlocker blocker(group);
    const auto previous = group->currentText();
    group->clear();
    group->addItem("Все группы");
    group->addItems(database.groups());
    group->setCurrentIndex(qMax(0, group->findText(previous)));
}

void MainWindow::filter()
{
    if (model->isDirty()) {
        summary->setText("Сначала сохраните или отмените правки.");
        return;
    }
    auto escapeQuotes = [](QString value) { return value.replace("'", "''"); };
    QStringList parts;
    auto needle = search->text().trimmed();
    if (!needle.isEmpty()) {
        needle.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_");
        parts << ("name LIKE '%" + escapeQuotes(needle) + "%' ESCAPE '\\'");
    }
    if (group->currentIndex() > 0) parts << ("grp = '" + escapeQuotes(group->currentText()) + "'");
    const auto criteria = parts.join(" AND ");
    // setFilter перечитывает модель; у SQLite LIKE нечувствителен к регистру только для ASCII.
    model->setFilter(criteria);
    if (!model->select()) warn(model->lastError().text());
    while (model->canFetchMore()) model->fetchMore();
    log("[FILTER] " + (criteria.isEmpty() ? QString("снят") : criteria));
    status();
}

void MainWindow::reload() { groups(); filter(); }

bool MainWindow::save()
{
    if (!model->isDirty()) return true;
    auto db = database.connection();
    if (!db.transaction()) { warn(db.lastError().text()); return false; }
    if (!model->submitAll() || !db.commit()) {
        const auto error = model->lastError().isValid() ? model->lastError() : db.lastError();
        db.rollback();
        model->revertAll();
        reload();
        warn("Правки не сохранены: " + error.text());
        return false;
    }
    log("[UPDATE] Правки записаны");
    reload();
    return true;
}

void MainWindow::add()
{
    if (!save()) return;
    QDialog dialog(this);
    dialog.setWindowTitle("Новый контакт");
    QFormLayout form(&dialog);
    QLineEdit name, phone, email, grp;
    grp.setText("Общие");
    form.addRow("Имя", &name);
    form.addRow("Телефон", &phone);
    form.addRow("Почта", &email);
    form.addRow("Группа", &grp);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    const Contact contact{name.text().trimmed(), phone.text().trimmed(), email.text().trimmed(), grp.text().trimmed()};
    if (contact.name.isEmpty() || contact.phone.isEmpty()) { warn("Имя и телефон обязательны"); return; }
    QString error;
    if (!database.insert(contact, error)) { warn(error); return; }
    log("[INSERT] Добавлен контакт: " + contact.name);
    reload();
}

void MainWindow::remove()
{
    if (model->isDirty()) { warn("Сначала сохраните или отмените правки."); return; }
    QList<int> rows;
    for (const auto &index : table->selectionModel()->selectedRows()) rows << index.row();
    if (rows.isEmpty()) { warn("Выберите строки"); return; }
    if (QMessageBox::question(this, "Удаление", QString("Удалить строк: %1?").arg(rows.size())) != QMessageBox::Yes) return;
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows) {
        if (!model->removeRow(row)) { const auto error = model->lastError().text(); model->revertAll(); reload(); warn(error); return; }
    }
    if (save()) log(QString("[DELETE] Удалено: %1").arg(rows.size()));
}

void MainWindow::batch(bool rollback)
{
    if (!save()) return;
    const QString existing = database.firstPhone();
    if (rollback && existing.isEmpty()) { warn("Сначала добавьте хотя бы один контакт"); return; }
    const QString suffix = QString::number(QDateTime::currentMSecsSinceEpoch());
    const int before = database.count();
    QString error;
    const bool result = database.bulkInsert({
        {"Пакет Первый", "+7910" + suffix, "", "Пакет"},
        {"Пакет Второй", "+7911" + suffix, "", "Пакет"},
        {"Пакет Третий", rollback ? existing : "+7912" + suffix, "", "Пакет"}
    }, error);
    const int after = database.count();
    reload();
    log(QString("[%1] Было: %2 | Стало: %3").arg(result ? "COMMIT" : "ROLLBACK").arg(before).arg(after));
    if (!result) {
        if (rollback && before == after) log("[ROLLBACK] " + error + ". База не изменилась.");
        else warn(error);
    }
}

void MainWindow::schemaError()
{
    QSqlQuery query(database.connection());
    if (!query.exec("SELECT * FROM no_such_table")) {
        const auto error = query.lastError();
        log(QString("[SCHEMA] Тип %1").arg(int(error.type())));
        warn(error.text());
    }
}
