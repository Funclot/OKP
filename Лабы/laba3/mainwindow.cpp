#include "mainwindow.h"
#include "colorwidget.h"
#include <QDebug>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRandomGenerator>
#include <QVBoxLayout>

namespace {
constexpr int START_MS = 600;
constexpr int STEP_MS = 200;
constexpr int MIN_MS = 50;
constexpr int MAX_MS = 5000;
constexpr int ONCE_MS = 350;
constexpr int PALETTE_COLUMNS = 4;
}

MainWindow::MainWindow(QWidget *parent) : QWidget(parent),
    m_canvas(new ColorWidget(this)), m_status(new QLabel(this)),
    m_info(new QLabel(this)), m_grid(new QGridLayout)
{
    setWindowTitle(QStringLiteral("ColorSwitcher"));
    resize(620, 510);
    m_canvas->setObjectName("canvas");
    m_status->setObjectName("status");
    m_status->setWordWrap(true);
    m_timer.setObjectName("timer");
    auto *root = new QVBoxLayout(this);
    root->addWidget(m_canvas, 1);
    root->addWidget(m_status);
    root->addWidget(m_info);
    auto *row = new QHBoxLayout;
    root->addLayout(row);
    connect(button(row, "start", "Старт/Стоп"), &QPushButton::clicked,
            this, &MainWindow::toggleTimer);
    const int step = STEP_MS;
    connect(button(row, "slow", "Медленнее"), &QPushButton::clicked,
            this, [this, step] { changeInterval(step); });
    connect(button(row, "fast", "Быстрее"), &QPushButton::clicked,
            this, [this, step] { changeInterval(-step); });
    connect(button(row, "mode", "Режим"), &QPushButton::clicked,
            this, &MainWindow::nextMode);
    connect(button(row, "once", "Один раз"), &QPushButton::clicked,
            this, [this] {
                QTimer::singleShot(ONCE_MS, this, [this] {
                    m_canvas->stepForward();
                    qDebug() << "[TIMER] singleShot";
                });
            });
    root->addWidget(new QLabel(QStringLiteral("Палитра: кнопки создаются при работе"), this));
    root->addLayout(m_grid);
    auto *paletteRow = new QHBoxLayout;
    root->addLayout(paletteRow);
    connect(button(paletteRow, "add", "+ Цвет"), &QPushButton::clicked, this, &MainWindow::addButton);
    connect(button(paletteRow, "clear", "Очистить палитру"), &QPushButton::clicked, this, &MainWindow::clearButtons);
    connect(button(paletteRow, "handler", "Сменить обработчик клика"), &QPushButton::clicked,
            this, [this] {
                m_alt = !m_alt;
                reconnectColor();
                if (!m_alt)
                    setWindowTitle(QStringLiteral("ColorSwitcher"));
                m_status->setText(m_alt ? QStringLiteral("Вариант Б: меняется заголовок")
                                    : QStringLiteral("Вариант А: меняется статус"));
                qDebug() << "[CANVAS] переподключение, Б =" << m_alt;
            });
    m_timer.setInterval(START_MS);
    updateInfo();
    reconnectTimer();
    reconnectColor();
    m_status->setText(QStringLiteral("ЛКМ — следующий цвет, ПКМ — предыдущий."));
}

MainWindow::~MainWindow()
{
    m_timer.stop();
    qDebug() << "[DESTROY] MainWindow";
}

QPushButton *MainWindow::button(QHBoxLayout *row, const QString &name, const QString &text)
{
    auto *item = new QPushButton(text, this);
    item->setObjectName(name);
    row->addWidget(item);
    return item;
}

QString MainWindow::modeName() const
{
    if (m_mode == Mode::Cycle) return QStringLiteral("Цикл");
    if (m_mode == Mode::Random) return QStringLiteral("Случайный");
    return QStringLiteral("Мигание");
}

void MainWindow::updateInfo()
{
    m_info->setText(QStringLiteral("Интервал: %1 мс   Режим: %2   Таймер: %3")
                      .arg(m_timer.interval()).arg(modeName(),
                          m_timer.isActive() ? QStringLiteral("включён") : QStringLiteral("выключен")));
}

void MainWindow::toggleTimer()
{
    if (m_timer.isActive()) {
        m_timer.stop();
        qDebug() << "[TIMER] stop()";
    } else {
        m_timer.start();
        qDebug() << "[TIMER] start(), interval =" << m_timer.interval();
    }
    updateInfo();
}

void MainWindow::changeInterval(int delta)
{
    m_timer.setInterval(qBound(MIN_MS, m_timer.interval() + delta, MAX_MS));
    updateInfo();
    qDebug() << "[TIMER] interval ->" << m_timer.interval();
}

void MainWindow::nextMode()
{
    if (m_mode == Mode::Cycle) m_mode = Mode::Random;
    else if (m_mode == Mode::Random) m_mode = Mode::Blink;
    else m_mode = Mode::Cycle;
    reconnectTimer();
    updateInfo();
    qDebug().noquote() << "[TIMER] режим ->" << modeName() << "(переподключение)";
}

// Перед подключением нового режима отключаем слот старого режима.
void MainWindow::reconnectTimer()
{
    disconnect(m_timeoutConn);
    if (m_mode == Mode::Cycle)
        m_timeoutConn = connect(&m_timer, &QTimer::timeout, this, [this] {
            m_canvas->stepForward();
            logTick();
        });
    else if (m_mode == Mode::Random)
        m_timeoutConn = connect(&m_timer, &QTimer::timeout, this, [this] {
            m_canvas->setRandomColor();
            logTick();
        });
    else
        m_timeoutConn = connect(&m_timer, &QTimer::timeout, this, [this] {
            m_canvas->toggleBlink();
            logTick();
        });
}

void MainWindow::logTick() const
{
    qDebug().noquote() << "[TIMER] timeout," << modeName() << m_canvas->currentColor().name();
}

// Один сигнал холста, два варианта обработки без пересоздания холста.
void MainWindow::reconnectColor()
{
    disconnect(m_colorConn);
    if (m_alt) {
        m_colorConn = connect(m_canvas, &ColorWidget::colorChanged, this, [this](const QColor &color) {
            setWindowTitle(QStringLiteral("ColorSwitcher — %1").arg(color.name()));
        });
    } else {
        m_colorConn = connect(m_canvas, &ColorWidget::colorChanged, this, [this](const QColor &color) {
            m_status->setText(QStringLiteral("Цвет холста: %1").arg(color.name()));
        });
    }
}

void MainWindow::addButton()
{
    const QColor color = QColor::fromHsv(QRandomGenerator::global()->bounded(360), 210, 230);
    auto *item = new PaletteButton(color, this);
    const int n = int(m_buttons.size());
    m_grid->addWidget(item, n / PALETTE_COLUMNS, n % PALETTE_COLUMNS);
    m_buttons.append(QPointer<PaletteButton>(item));
    // Цвет берём по значению, указатель на кнопку в лямбду не нужен.
    m_links.append(connect(item, &QPushButton::clicked, this, [this, color] {
        m_canvas->addColor(color);
        m_status->setText(QStringLiteral("Добавлен цвет %1").arg(color.name()));
        qDebug().noquote() << "[DYNAMIC] нажата кнопка" << color.name();
    }));
    m_status->setText(QStringLiteral("Создана кнопка %1").arg(color.name()));
    qDebug().noquote() << "[DYNAMIC] создано соединение" << color.name();
}

// Сначала перестаём принимать сигналы кнопок, затем удаляем их.
void MainWindow::clearButtons()
{
    for (const auto &link : m_links)
        disconnect(link);
    m_links.clear();
    for (const auto &item : m_buttons) {
        if (item) {
            m_grid->removeWidget(item);
            item->hide();
            item->deleteLater();
        }
    }
    m_buttons.clear();
    m_canvas->resetPalette();
    m_status->setText(QStringLiteral("Палитра очищена, соединения разорваны."));
    qDebug() << "[DYNAMIC] палитра очищена";
}

