#include "window.h"
#include "chart.h"
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QSqlTableModel>
#include <QStatusBar>
#include <QStyle>
#include <QTableView>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

Window::Window(Rates &rates, bool preview) : m_rates(rates), m_preview(preview)
{
    setWindowTitle(QStringLiteral("Конвертер валют"));
    resize(940, 720);
    auto *root = new QWidget(this);
    auto *layout = new QVBoxLayout(root);
    auto *form = new QFormLayout;
    setCentralWidget(root);
    layout->addLayout(form);

    m_from = new QComboBox(root);
    m_to = new QComboBox(root);
    m_date = new QDateEdit(QDate::currentDate(), root);
    m_date->setMaximumDate(QDate::currentDate());
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_amount = new QDoubleSpinBox(root);
    m_amount->setRange(0, 1000000000);
    m_amount->setValue(100);
    m_result = new QLabel(root);
    m_result->setWordWrap(true);
    m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(QStringLiteral("Из валюты:"), m_from);
    form->addRow(QStringLiteral("В валюту:"), m_to);
    form->addRow(QStringLiteral("На дату:"), m_date);
    form->addRow(QStringLiteral("Сумма:"), m_amount);
    form->addRow(QStringLiteral("Результат:"), m_result);
    auto *swap = new QPushButton(QStringLiteral("Поменять валюты местами"), root);
    form->addRow(swap);

    m_find = new QLineEdit(root);
    m_find->setPlaceholderText(QStringLiteral("Поиск по коду, дате или источнику"));
    layout->addWidget(m_find);

    auto *split = new QSplitter(Qt::Vertical, root);
    m_table = new QTableView(split);
    m_model = new QSqlTableModel(this, rates.database());
    m_model->setTable(QStringLiteral("rates"));
    m_model->setSort(0, Qt::DescendingOrder);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("Дата"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("Валюта"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("Руб. за 1 ед."));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("Источник"));
    m_filter = new QSortFilterProxyModel(this);
    m_filter->setSourceModel(m_model);
    m_filter->setFilterKeyColumn(-1);
    m_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_table->setModel(m_filter);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(0, Qt::DescendingOrder);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    auto *chartArea = new QWidget(split);
    auto *chartLayout = new QVBoxLayout(chartArea);
    auto *chartForm = new QFormLayout;
    m_chartCode = new QComboBox(chartArea);
    chartForm->addRow(QStringLiteral("Валюта на графике:"),m_chartCode);
    chartLayout->addLayout(chartForm);
    m_chart = new Chart(chartArea);
    chartLayout->addWidget(m_chart);
    split->addWidget(m_table);
    split->addWidget(chartArea);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    layout->addWidget(split, 1);

    auto *file = menuBar()->addMenu(QStringLiteral("Файл"));
    auto *data = menuBar()->addMenu(QStringLiteral("Курсы"));
    auto *view = menuBar()->addMenu(QStringLiteral("Вид"));
    auto *help = menuBar()->addMenu(QStringLiteral("Справка"));
    auto *bar = addToolBar(QStringLiteral("Действия"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *add = data->addAction(QIcon(QStringLiteral(":/icons/add.svg")), QStringLiteral("Добавить"));
    auto *edit = data->addAction(QStringLiteral("Изменить"));
    auto *del = data->addAction(QStringLiteral("Удалить"));
    auto *load = data->addAction(QIcon(QStringLiteral(":/icons/load.svg")), QStringLiteral("Загрузить из ЦБ"));
    load->setObjectName(QStringLiteral("loadCbr"));
    auto *save = file->addAction(QStringLiteral("Экспорт JSON"));
    auto *open = file->addAction(QStringLiteral("Импорт JSON"));
    auto *quit = file->addAction(QStringLiteral("Выход"));
    auto *find = view->addAction(QStringLiteral("Найти"));
    auto *theme = view->addAction(QStringLiteral("Тёмная тема"));
    theme->setCheckable(true);
    auto *about = help->addAction(QStringLiteral("О программе"));
    for (QAction *action : { add, edit, del, load }) bar->addAction(action);
    add->setShortcut(QKeySequence::New);
    del->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
    save->setShortcut(QKeySequence::Save);
    find->setShortcut(QKeySequence::Find);

    m_net = new QNetworkAccessManager(this);
    auto *delay = new QTimer(this);
    delay->setSingleShot(true);
    delay->setInterval(160);
    connect(m_find, &QLineEdit::textChanged, this, [delay] { delay->start(); });
    connect(delay, &QTimer::timeout, this, [this] { m_filter->setFilterFixedString(m_find->text()); });
    connect(add, &QAction::triggered, this, [this] { change(false); });
    connect(edit, &QAction::triggered, this, [this] { change(true); });
    connect(del, &QAction::triggered, this, &Window::removeRate);
    connect(load, &QAction::triggered, this, &Window::loadCbr);
    connect(save, &QAction::triggered, this, &Window::saveFile);
    connect(open, &QAction::triggered, this, &Window::openFile);
    connect(quit, &QAction::triggered, this, &Window::close);
    connect(find, &QAction::triggered, m_find, [this] { m_find->setFocus(); m_find->selectAll(); });
    connect(theme, &QAction::toggled, this, &Window::setTheme);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::information(this, QStringLiteral("О программе"),
            QStringLiteral("Учебный проект №22. Курсы указаны за 1 единицу валюты. "
                           "Демозначения помечены отдельно и не являются курсами ЦБ."));
    });
    connect(m_table, &QTableView::doubleClicked, this, [this] { change(true); });
    for (QComboBox *box : {m_from, m_to})
        connect(box, &QComboBox::currentTextChanged, this, &Window::convert);
    connect(m_chartCode, &QComboBox::currentTextChanged, this, [this](const QString &code) {
        m_chart->setRates(code, m_rates.list(code,30));
    });
    connect(m_amount, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &Window::convert);
    connect(m_date, &QDateEdit::dateChanged, this, &Window::convert);
    connect(swap, &QPushButton::clicked, this, [this] {
        const QString from = m_from->currentText();
        m_from->setCurrentText(m_to->currentText());
        m_to->setCurrentText(from);
    });

    updateView();
    if (!m_preview) {
        QSettings settings;
        restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
        theme->setChecked(settings.value(QStringLiteral("dark"),false).toBool());
    }
    statusBar()->showMessage(m_from->count() == 1
        ? QStringLiteral("Загрузите курсы из ЦБ или добавьте курс вручную.")
        : QStringLiteral("Кэш доступен без интернета."));
}

// После записи в SQLite перечитываем модель, список кодов и график.
void Window::updateView()
{
    m_model->select();
    QStringList codes;
    for (const Rate &rate : m_rates.list()) if (!codes.contains(rate.code)) codes.append(rate.code);
    codes.sort();
    for (QComboBox *box : {m_from, m_to, m_chartCode}) {
        const bool chart = box == m_chartCode;
        QString code = box->currentText();
        if (code.isEmpty() || (box == m_from && box->count() == 1))
            code = box == m_to ? QStringLiteral("RUB") : QStringLiteral("USD");
        const QSignalBlocker blocker(box);
        box->clear();
        if (!chart) box->addItem(QStringLiteral("RUB"));
        box->addItems(codes);
        if (box->findText(code) >= 0) box->setCurrentText(code);
        else if (box == m_from && !codes.isEmpty()) box->setCurrentIndex(1);
    }
    m_chart->setRates(m_chartCode->currentText(), m_chartCode->count()
        ? m_rates.list(m_chartCode->currentText(),30) : QList<Rate>{});
    convert();
}

void Window::convert()
{
    if (m_from->count() == 1) {
        m_result->setText(QStringLiteral("Загрузите курсы из ЦБ или добавьте курс вручную."));
        return;
    }
    const Rate from = m_rates.latest(m_from->currentText(),m_date->date());
    const Rate to = m_rates.latest(m_to->currentText(),m_date->date());
    if (from.value <= 0 || to.value <= 0) {
        m_result->setText(QStringLiteral("Нет курса на эту дату или раньше."));
        return;
    }
    m_result->setText(QStringLiteral("%1 %2  (%3: %4, %5; %2: %6, %7)")
        .arg(locale().toString(m_amount->value()*from.value/to.value,'f',2),to.code,from.code,
             dateText(from.date),from.source,dateText(to.date),to.source));
}

void Window::closeEvent(QCloseEvent *event)
{
    if (!m_preview) {
        QSettings settings;
        settings.setValue(QStringLiteral("geometry"),saveGeometry());
        settings.setValue(QStringLiteral("dark"),m_dark);
    }
    QMainWindow::closeEvent(event);
}

void Window::setTheme(bool dark)
{
    m_dark = dark;
    if (!dark) { qApp->setPalette(QApplication::style()->standardPalette()); return; }
    QPalette p;
    p.setColor(QPalette::Window,QColor("#252930"));
    p.setColor(QPalette::WindowText,Qt::white);
    p.setColor(QPalette::Base,QColor("#1c2028"));
    p.setColor(QPalette::AlternateBase,QColor("#252930"));
    p.setColor(QPalette::Text,Qt::white);
    p.setColor(QPalette::Button,QColor("#343943"));
    p.setColor(QPalette::ButtonText,Qt::white);
    p.setColor(QPalette::Highlight,QColor("#2567a8"));
    p.setColor(QPalette::HighlightedText,Qt::white);
    qApp->setPalette(p);
}
