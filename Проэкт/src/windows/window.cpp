#include "window.h"
#include "chart.h"
#include "items.h"
#include "effects.h"
#include "files.h"
#include "filemanager.h"
#include "currencycalc.h"
#include "currencyapi.h"
#include "platform.h"
#include "udpsync.h"
#include "ratetable.h"
#include "projectui.h"
#include <QThread>
#include <QProgressBar>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QDebug>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QSystemTrayIcon>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>

#include <QStatusBar>
#include <QStyle>
#include <QListView>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

namespace {
constexpr int INITIAL_WIDTH = 940;
constexpr int INITIAL_HEIGHT = 720;
constexpr int AUTOSAVE_INTERVAL_MS = 60000;
constexpr int SEARCH_DELAY_MS = 160;
constexpr int SAVE_DELAY_MS = 350;
constexpr int CHART_POINT_LIMIT = 30;
constexpr int PROGRESS_WIDTH = 150;
constexpr double MAX_AMOUNT = 1000000000.0;
constexpr double DEFAULT_AMOUNT = 100.0;
}

// Связывает виджеты с моделями, сетью, SQLite и действиями пользователя.
Window::Window(Rates &rates, const QString &dir, bool preview) : m_rates(rates), m_dir(dir), m_preview(preview)
{
    setWindowTitle(QStringLiteral("Конвертер валют"));
    setWindowIcon(QIcon(QStringLiteral(":/images/currency.svg")));
    resize(INITIAL_WIDTH, INITIAL_HEIGHT);
    auto *root = new QWidget(this);
    auto *layout = new QVBoxLayout(root);
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    setCentralWidget(root);
    layout->addLayout(form);

    m_from = new QComboBox(root);
    m_to = new QComboBox(root);
    m_date = new QDateEdit(QDate::currentDate(), root);
    m_date->setMaximumDate(QDate::currentDate());
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_amount = new QDoubleSpinBox(root);
    m_amount->setRange(0, MAX_AMOUNT);
    m_amount->setValue(DEFAULT_AMOUNT);
    m_amount->setObjectName(QStringLiteral("conversionAmount"));
    NumericFilter::attach(m_amount);
    m_result = new QLabel(root);
    m_result->setObjectName(QStringLiteral("conversionResult"));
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
    m_find->setObjectName(QStringLiteral("rateSearch"));
    m_find->setPlaceholderText(QStringLiteral("Поиск по коду, дате или источнику"));
    auto *search = new QHBoxLayout;
    search->addWidget(m_find);
    m_spinner = new Spinner(root);
    search->addWidget(m_spinner);
    layout->addLayout(search);

    auto *split = new QSplitter(Qt::Vertical, root);
    m_table = new QListView(split);
    m_table->setObjectName(QStringLiteral("rateView"));
    m_model = new ItemModel(rates, this);
    m_filter = new QSortFilterProxyModel(this);
    m_filter->setSourceModel(m_model);
    m_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_table->setModel(m_filter);
    m_table->setItemDelegate(new ItemDelegate(m_table));
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked);
    connect(m_model, &ItemModel::dataChanged, this, [this] {
        QTimer::singleShot(0, this, [this] { updateView(); note(QStringLiteral("Курс изменён.")); });
    });

    auto *chartArea = new QWidget(split);
    auto *chartLayout = new QVBoxLayout(chartArea);
    auto *chartForm = new QFormLayout;
    m_chartCode = new QComboBox(chartArea);
    chartForm->addRow(QStringLiteral("Валюта на графике:"),m_chartCode);
    chartLayout->addLayout(chartForm);
    m_chart = new Chart(chartArea);
    chartLayout->addWidget(m_chart);
    auto *drawingTools = new QHBoxLayout;
    auto *drawingMode = new QComboBox(chartArea);
    drawingMode->setAccessibleName(QStringLiteral("Инструмент графика"));
    drawingMode->addItem(QStringLiteral("Выбор точки"));
    drawingMode->addItem(QStringLiteral("Тренд-линия"));
    drawingMode->addItem(QStringLiteral("Карандаш"));
    drawingMode->setToolTip(QStringLiteral("Тренд-линия и карандаш: зажмите левую кнопку и ведите по графику."));
    auto *undoDrawing = new QPushButton(QStringLiteral("Отменить"), chartArea);
    auto *clearDrawings = new QPushButton(QStringLiteral("Очистить"), chartArea);
    undoDrawing->setToolTip(QStringLiteral("Отменить последний рисунок выбранной валюты"));
    clearDrawings->setToolTip(QStringLiteral("Убрать рисунки выбранной валюты, не удаляя курсы"));
    drawingTools->addWidget(drawingMode, 1);
    drawingTools->addWidget(undoDrawing);
    drawingTools->addWidget(clearDrawings);
    chartLayout->insertLayout(1, drawingTools);
    connect(drawingMode, &QComboBox::currentIndexChanged, m_chart, [this](int index) {
        m_chart->setMode(index == 1 ? Chart::Mode::TrendLine :
                         index == 2 ? Chart::Mode::Pencil : Chart::Mode::Select);
    });
    connect(undoDrawing, &QPushButton::clicked, m_chart, &Chart::undoDrawing);
    connect(clearDrawings, &QPushButton::clicked, m_chart, &Chart::clearDrawings);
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
    auto *clear = data->addAction(QStringLiteral("Очистить список"));
    auto *edit = data->addAction(QStringLiteral("Изменить"));
    auto *del = data->addAction(QStringLiteral("Удалить"));
    auto *load = data->addAction(QIcon(QStringLiteral(":/icons/load.svg")), QStringLiteral("Загрузить из ЦБ"));
    load->setObjectName(QStringLiteral("loadCbr"));
    auto *loadJson = data->addAction(QStringLiteral("Загрузить из JSON API"));
    loadJson->setObjectName(QStringLiteral("loadJsonCbr"));
    auto *sql = data->addAction(QStringLiteral("Таблица SQLite"));
    auto *udp = data->addAction(QStringLiteral("Обмен по UDP"));
    auto *sync = new ProjectUdpSync(this);
    connect(sql, &QAction::triggered, this, [this] {
        if (showRateTable(this, m_rates)) { updateView(); note(QStringLiteral("Таблица SQLite обновлена.")); }
    });
    connect(udp, &QAction::triggered, this, [this,sync] {
        Rate rate;
        selected(rate);
        if (showProjectUdp(this, *sync, m_rates, rate)) updateView();
    });
    auto *keep = file->addAction(QStringLiteral("Сохранить данные"));
    auto *browse = file->addAction(QStringLiteral("Файлы проекта"));
    auto *save = file->addAction(QStringLiteral("Экспорт JSON / XML"));
    auto *open = file->addAction(QStringLiteral("Импорт JSON / XML"));
    auto *compare = file->addAction(QStringLiteral("Сравнить JSON и XML"));
    connect(compare, &QAction::triggered, this, [this] {
        QMessageBox::information(this, QStringLiteral("Сравнение форматов"), compareExchangeFormats(m_rates.list()));
    });
    auto *quit = file->addAction(QStringLiteral("Выход"));
    auto *find = view->addAction(QStringLiteral("Найти"));
    find->setObjectName(QStringLiteral("findRateAction"));
    auto *theme = view->addAction(QStringLiteral("Тёмная тема"));
    theme->setCheckable(true);
    auto *about = help->addAction(QStringLiteral("О программе"));
    auto *system = help->addAction(QStringLiteral("Сведения о системе"));
    auto *notify = help->addAction(QStringLiteral("Отправить уведомление"));
    auto *tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/icons/load.svg")), this);
    tray->setToolTip(QStringLiteral("Конвертер валют"));
#if defined(Q_OS_WIN)
    if (!m_preview && QSystemTrayIcon::isSystemTrayAvailable()) tray->show();
    auto *minimize = view->addAction(QStringLiteral("Свернуть в трей"));
    connect(minimize, &QAction::triggered, this, [this,tray] {
        if (tray->isVisible()) hide();
        else note(QStringLiteral("Системный трей недоступен."));
    });
    connect(tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            showNormal(); raise(); activateWindow();
        }
    });
#endif
    connect(system, &QAction::triggered, this, [this] {
        QMessageBox::information(this, QStringLiteral("Сведения о системе"), currencyPlatformSummary(m_dir));
    });
    connect(notify, &QAction::triggered, this, [this,tray] {
        currencyNotify(QStringLiteral("Конвертер валют"), QStringLiteral("Приложение готово к работе."), tray);
        note(QStringLiteral("Проверка уведомления. Если системный способ недоступен, см. журнал."));
    });
    for (QAction *action : { add, edit, del, load }) bar->addAction(action);
    auto *buttons = new QHBoxLayout;
    form->addRow(buttons);
    const auto addButton = [root,buttons](const QString &title, QAction *action) {
        auto *button = new QPushButton(title, root);
        buttons->addWidget(button);
        QObject::connect(button, &QPushButton::clicked, action, &QAction::trigger);
    };
    addButton(QStringLiteral("Добавить"), add);
    addButton(QStringLiteral("Удалить"), del);
    addButton(QStringLiteral("Сохранить"), keep);
    auto *settingsAction = view->addAction(QStringLiteral("Настройки"));
    addButton(QStringLiteral("Настройки"), settingsAction);
    connect(settingsAction, &QAction::triggered, this, [this,theme] {
        FadeDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("Настройки"));
        auto *fields = new QVBoxLayout(&dialog);
        auto *dark = new QCheckBox(QStringLiteral("Тёмная тема"), &dialog);
        dark->setChecked(theme->isChecked());
        fields->addWidget(dark);
        connect(dark, &QCheckBox::toggled, theme, &QAction::setChecked);
        dialog.exec();
    });
    connect(clear, &QAction::triggered, this, &Window::clearRates);
    // Сочетания принадлежат пунктам меню и видны пользователю рядом с командами.
    const auto shortcut = [](QKeySequence::StandardKey key, QAction *action) {
        action->setShortcuts(key);
        action->setShortcutContext(Qt::WindowShortcut);
    };
    shortcut(QKeySequence::New, add);
    shortcut(QKeySequence::Save, keep);
    shortcut(QKeySequence::Find, find);
    for (QAction *action : { add, edit, del, load, keep, save, open, find, clear })
        connect(action, &QAction::triggered, this, [action] { qInfo().noquote() << action->text(); });
    del->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));



    connect(keep, &QAction::triggered, this, [this] { saveLocal(true); });
    connect(browse, &QAction::triggered, this, [this] { showFiles(this, m_dir); });
    auto *autosave = new QTimer(this);
    autosave->setInterval(AUTOSAVE_INTERVAL_MS);
    autosave->setObjectName(QStringLiteral("autosaveTimer"));
    m_saveDelay = new QTimer(this);
    m_saveDelay->setSingleShot(true);
    m_saveDelay->setInterval(SAVE_DELAY_MS);
    connect(m_saveDelay, &QTimer::timeout, this, [this] { saveLocal(); });
    connect(autosave, &QTimer::timeout, this, [this] { saveLocal(); });
    autosave->start();
    m_api = new CurrencyApiClient(m_dir, this);
    connect(loadJson, &QAction::triggered, this, [this] {
        if (m_loading) { note(QStringLiteral("Загрузка уже идёт.")); return; }
        m_loading = true;
        m_spinner->setBusy(true);
        note(QStringLiteral("Загружаю свежие курсы из JSON API…"));
        m_api->fetchJson();
    });
    connect(m_api, &CurrencyApiClient::ratesReceived, this, [this](const QList<Rate> &rates, bool cached) {
        m_loading = false;
        m_spinner->setBusy(false);
        if (rates.isEmpty() || !m_rates.save(rates)) {
            const QString error = rates.isEmpty() ? QStringLiteral("Источник не вернул курсы.") : m_rates.error();
            qWarning().noquote() << error;
            note(error);
            return;
        }
        updateView();
        const QString label = cached ? QStringLiteral("Из кэша") : rates.first().source;
        const QString message = QStringLiteral("%1: сохранено %2 курсов за %3.")
            .arg(label).arg(rates.size()).arg(dateText(rates.first().date));
        const QString warning = m_api->lastWarning();
        if (!warning.isEmpty()) qWarning().noquote() << warning;
        note(warning.isEmpty() ? message : message + QStringLiteral(" ") + warning);
    });
    connect(m_api, &CurrencyApiClient::errorOccurred, this, [this](const QString &message) {
        m_loading = false;
        m_spinner->setBusy(false);
        qWarning().noquote() << message;
        note(QStringLiteral("Не удалось обновить курсы: %1. Сохранённые курсы доступны.").arg(message));
    });
    auto *delay = new QTimer(this);
    delay->setSingleShot(true);
    delay->setInterval(SEARCH_DELAY_MS);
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
            QStringLiteral("Конвертер валют. Курсы указаны за одну единицу валюты. "
                           "История доступна без интернета после загрузки."));
    });
    for (QComboBox *box : {m_from, m_to})
        connect(box, &QComboBox::currentTextChanged, this, &Window::convert);
    connect(m_chartCode, &QComboBox::currentTextChanged, this, [this](const QString &code) {
        m_chart->setRates(code, m_rates.list(code, CHART_POINT_LIMIT));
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
    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(PROGRESS_WIDTH);
    m_progress->hide();
    statusBar()->addPermanentWidget(m_progress);
    statusBar()->showMessage(m_from->count() == 1
        ? QStringLiteral("Загрузите курсы из ЦБ или добавьте курс вручную.")
        : QStringLiteral("Кэш доступен без интернета."));
}

// После записи в SQLite перечитываем модель, список кодов и график.
void Window::updateView()
{
    m_model->reload();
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
        ? m_rates.list(m_chartCode->currentText(), CHART_POINT_LIMIT) : QList<Rate>{});
    convert();
    // Серия быстрых операций приводит к одной записи резервной копии.
    m_saveDelay->start();
}

// Load the effective quotes and calculate through the shared guarded formula.
void Window::convert()
{
    Q_ASSERT(m_from && m_to && m_date && m_amount);
    if (m_from->count() == 1) {
        m_result->setText(QStringLiteral("Загрузите курсы из ЦБ или добавьте курс вручную."));
        return;
    }
    const Rate from = m_rates.latest(m_from->currentText(),m_date->date());
    const Rate to = m_rates.latest(m_to->currentText(),m_date->date());
    const auto converted = convertAmount(m_amount->value(), from.value, to.value);
    if (!converted) {
        m_result->setText(QStringLiteral("Нет курса на эту дату или раньше."));
        return;
    }
    m_result->setText(QStringLiteral("%1 %2  (%3: %4, %5; %2: %6, %7)")
        .arg(locale().toString(*converted, 'f', 2),to.code,from.code,
             dateText(from.date),from.source,dateText(to.date),to.source));
}

// Сохраняет геометрию, тему и последнюю резервную копию.
void Window::closeEvent(QCloseEvent *event)
{
    if (!m_preview) {
        if (m_saveDelay && m_saveDelay->isActive()) saveLocal();
        QSettings settings;
        settings.setValue(QStringLiteral("geometry"),saveGeometry());
        settings.setValue(QStringLiteral("dark"),m_dark);
    }
    QMainWindow::closeEvent(event);
}

// Apply palette changes to existing widgets without reconstructing the UI.
void Window::setTheme(bool dark)
{
    m_dark = dark;
    if (!dark) {
        qApp->setStyleSheet({});
        qApp->setPalette(QApplication::style()->standardPalette());
        return;
    }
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
    QFile style(QStringLiteral(":/styles/dark.qss"));
    if (style.open(QIODevice::ReadOnly))
        qApp->setStyleSheet(QString::fromUtf8(style.readAll()));
}

// Останавливает активный импорт до разрушения SQLite и виджетов.
Window::~Window()
{
    if (m_thread) {
        if (m_import) m_import->cancel();
        m_thread->quit();
        m_thread->wait();
    }
}
