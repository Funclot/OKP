#include "mainwindow.h"
#include "purchase_delegate.h"

#include <QDebug>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QStringListModel>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Менеджер списка покупок — Model-View"));
    resize(520, 430);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);
    layout->addWidget(new QLabel(QStringLiteral("<b>Список покупок</b>"), this));

    model = new QStringListModel(this);
    model->setStringList({QStringLiteral("Молоко"), QStringLiteral("Хлеб"),
                          QStringLiteral("Яблоки")});
    view = new QListView(this);
    view->setModel(model);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::DoubleClicked);
    view->setItemDelegate(new PurchaseDelegate(view));
    layout->addWidget(view, 1);

    auto *inputRow = new QHBoxLayout;
    input = new QLineEdit(this);
    input->setPlaceholderText(QStringLiteral("Новый товар…"));
    auto *addButton = new QPushButton(QStringLiteral("Добавить"), this);
    inputRow->addWidget(input, 1);
    inputRow->addWidget(addButton);
    layout->addLayout(inputRow);

    auto *buttons = new QHBoxLayout;
    removeButton = new QPushButton(QStringLiteral("Удалить выделенное"), this);
    auto *clearButton = new QPushButton(QStringLiteral("Очистить"), this);
    buttons->addWidget(removeButton);
    buttons->addWidget(clearButton);
    buttons->addStretch();
    layout->addLayout(buttons);

    status = new QLabel(this);
    layout->addWidget(status);
    connect(addButton, &QPushButton::clicked, this, &MainWindow::addItem);
    connect(input, &QLineEdit::returnPressed, this, &MainWindow::addItem);
    connect(removeButton, &QPushButton::clicked, this, &MainWindow::removeSelected);
    connect(clearButton, &QPushButton::clicked, this, &MainWindow::clearAll);
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::updateStatus);
    connect(model, &QStringListModel::rowsInserted, this, &MainWindow::updateStatus);
    connect(model, &QStringListModel::rowsRemoved, this, &MainWindow::updateStatus);
    connect(model, &QStringListModel::modelReset, this, &MainWindow::updateStatus);
    updateStatus();
    qDebug() << "[INIT] ShoppingList";
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow";
}

void MainWindow::addItem()
{
    const QString text = input->text().trimmed();
    if (text.isEmpty())
        return;

    const int row = model->rowCount();
    model->insertRow(row);
    model->setData(model->index(row, 0), text, Qt::EditRole);
    input->clear();
    input->setFocus();
    qDebug() << "[CRUD] add:" << text << "count:" << model->rowCount();
}

void MainWindow::removeSelected()
{
    const auto selected = view->selectionModel()->selectedIndexes();
    if (selected.isEmpty())
        return;

    const int row = selected.first().row();
    model->removeRow(row);
    qDebug() << "[CRUD] remove row:" << row << "count:" << model->rowCount();
}

void MainWindow::clearAll()
{
    model->setStringList({});
    qDebug() << "[CRUD] clear, count:" << model->rowCount();
}

void MainWindow::updateStatus()
{
    const bool selected = view->selectionModel()->hasSelection();
    removeButton->setEnabled(selected);
    status->setText(QStringLiteral("Элементов в модели: %1 | Выделение: %2")
                    .arg(model->rowCount())
                    .arg(selected ? QStringLiteral("есть") : QStringLiteral("нет")));
}
