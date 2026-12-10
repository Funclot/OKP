#include "mainwindow.h"

#include <QApplication>
#include <QFont>

namespace {
constexpr int WINDOW_WIDTH = 570;
constexpr int WINDOW_HEIGHT = 355;
constexpr int MARGIN = 16;
constexpr int GAP = 9;
}

MainWindow::MainWindow(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow";
}

void MainWindow::setupUi()
{
    setObjectName(QStringLiteral("MainWindow"));
    setWindowTitle(QStringLiteral("Лаба №2: дерево объектов Qt"));
    resize(WINDOW_WIDTH, WINDOW_HEIGHT);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(MARGIN, MARGIN, MARGIN, MARGIN);
    m_rootLayout->setSpacing(GAP);

    auto title = new LogLabel(QStringLiteral("Дерево объектов Qt"), this);
    QFont font = title->font();
    font.setBold(true);
    title->setFont(font);
    m_rootLayout->addWidget(title);

    auto input = new LogLineEdit(this);
    input->setPlaceholderText(QStringLiteral("Поле ввода принадлежит главному окну"));
    m_rootLayout->addWidget(input);

    m_panel = new LogPanel(QStringLiteral("Панель-владелец"), this);
    m_rootLayout->addWidget(m_panel);
    m_panelLayout = new QVBoxLayout(m_panel);
    m_panelLayout->addWidget(new LogButton(QStringLiteral("Статическая кнопка внутри панели"), m_panel));
    m_movable = new LogButton(QStringLiteral("Перемещаемая кнопка (в панели)"), m_panel);
    m_movable->setObjectName(QStringLiteral("movable"));
    m_panelLayout->addWidget(m_movable);

    m_moveButton = new LogButton(QStringLiteral("Переместить виджет: панель ↔ окно"), this);
    m_moveButton->setObjectName(QStringLiteral("move"));
    m_deleteButton = new LogButton(QStringLiteral("Удалить панель (deleteLater)"), this);
    m_deleteButton->setObjectName(QStringLiteral("delete"));
    auto detachButton = new LogButton(QStringLiteral("Демо setParent(nullptr)"), this);
    detachButton->setObjectName(QStringLiteral("detach"));
    connect(m_moveButton, &QPushButton::clicked, this, &MainWindow::moveMovableWidget);
    connect(m_deleteButton, &QPushButton::clicked, this, &MainWindow::deletePanel);
    connect(detachButton, &QPushButton::clicked, this, &MainWindow::demoDetaching);
    m_rootLayout->addWidget(m_moveButton);
    m_rootLayout->addWidget(m_deleteButton);
    m_rootLayout->addWidget(detachButton);

    m_status = new LogLabel(QStringLiteral("Статус"), this);
    m_status->setObjectName(QStringLiteral("status"));
    m_status->setWordWrap(true);
    m_rootLayout->addWidget(m_status);
    m_rootLayout->addStretch();
    setStatus(QStringLiteral("Окно готово. Перемещаемая кнопка принадлежит панели."));
}

void MainWindow::setStatus(const QString &text)
{
    m_status->setText(text);
}

// Layout отвечает за расположение, а parent — за владение.
void MainWindow::moveMovableWidget()
{
    if (!m_movable || !m_panel || !m_panelLayout)
        return;

    if (m_movable->parentWidget() == m_panel.data()) {
        m_panelLayout->removeWidget(m_movable);
        m_movable->setParent(this);
        m_rootLayout->insertWidget(m_rootLayout->indexOf(m_moveButton), m_movable);
        m_movable->setText(QStringLiteral("Перемещаемая кнопка (в окне)"));
    } else {
        m_rootLayout->removeWidget(m_movable);
        m_movable->setParent(m_panel);
        m_panelLayout->addWidget(m_movable);
        m_movable->setText(QStringLiteral("Перемещаемая кнопка (в панели)"));
    }
    // setParent скрывает переехавший QWidget.
    m_movable->show();
    const QString owner = m_movable->parentWidget()->objectName();
    qDebug() << "[SET_PARENT] Новый владелец:" << owner;
    setStatus(QStringLiteral("Новый владелец кнопки: %1.").arg(owner));
}

// Ставим удаление в очередь, а результат смотрим в следующем обороте цикла.
void MainWindow::deletePanel()
{
    if (!m_panel)
        return;

    m_deleteButton->setEnabled(false);
    m_moveButton->setEnabled(false);
    qDebug() << "[DELETE_LATER]" << m_panel->objectName();
    setStatus(QStringLiteral("Панель поставлена в очередь на удаление."));
    connect(m_panel.data(), &QObject::destroyed, this, [this] {
        // Этот слот ставится в очередь и отработает после удаления детей.
        const bool panelGone = m_panel.isNull();
        const bool buttonAlive = !m_movable.isNull();
        qDebug() << "[RESULT] Панель удалена:" << panelGone
                 << "| перемещаемая кнопка жива:" << buttonAlive;
        setStatus(buttonAlive
            ? QStringLiteral("Панель удалена. Перемещаемая кнопка осталась в окне.")
            : QStringLiteral("Панель удалена вместе с обеими своими кнопками."));
    }, Qt::QueuedConnection);
    m_panel->deleteLater();
}

// У временной панели остаётся ровно один ребёнок; за вторую метку отвечаем сами.
void MainWindow::demoDetaching()
{
    auto owner = new LogPanel(QStringLiteral("TempOwner"), this);
    owner->hide();
    new LogLabel(QStringLiteral("Ребёнок TempOwner"), owner);
    QPointer<LogLabel> label = new LogLabel(QStringLiteral("Отвязанный ребёнок TempOwner"), owner);

    const qsizetype before = owner->children().size();
    label->setParent(nullptr);
    qDebug() << "[DETACH] Детей до и после:" << before << owner->children().size();
    setStatus(QStringLiteral("TempOwner: детей было 2, осталось 1. Вторая метка отвязана."));
    // После уничтожения владельца даём его деструктору закончить работу с детьми.
    connect(owner, &QObject::destroyed, qApp, [label] {
        if (label) {
            qDebug() << "[DETACH] Отвязанная метка пережила владельца; удаляем отдельно";
            label->deleteLater();
        }
    }, Qt::QueuedConnection);
    owner->deleteLater();
}

