#include "mainwindow.h"

#include "protocol.h"
#include "udpchat.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>
MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    m_chat = new UdpChat(this);
    connect(m_chat, &UdpChat::messageReceived, this,
&MainWindow::onMessageReceived);
    connect(m_chat, &UdpChat::peerFound, this, &MainWindow::onPeerFound);
    connect(m_chat, &UdpChat::peerLeft, this, &MainWindow::onPeerLeft);
    connect(m_chat, &UdpChat::deliveryConfirmed, this,
&MainWindow::onDeliveryConfirmed);
    connect(m_chat, &UdpChat::networkError, this, [this](const QString &message)
{
        log(QStringLiteral("[ERROR] %1").arg(message));
    });
    connect(m_chat, &UdpChat::logLine, this, [this](const QString &line) {
log(line); });

   m_ackTimer = new QTimer(this);
   m_ackTimer->setInterval(1000);
   connect(m_ackTimer, &QTimer::timeout, this, &MainWindow::checkPendingAcks);

    m_addressLabel->setText(QStringLiteral("Локальные адреса: %1")
                            .arg(UdpChat::localAddresses().join(QStringLiteral(", "))));
    setRunningUi(false);
    log(QStringLiteral("[INIT] укажите имя и порт, затем запустите сеть"));
}

MainWindow::~MainWindow() = default;

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Чат по UDP – QUdpSocket"));
    resize(1000, 700);

   m_rootLayout = new QVBoxLayout(this);
   m_rootLayout->setContentsMargins(12, 12, 12, 12);
   m_rootLayout->setSpacing(8);

   auto *settingsRow = new QHBoxLayout();
   m_nameEdit = new QLineEdit(this);
   m_nameEdit->setPlaceholderText(QStringLiteral("Ваше имя"));
   m_nameEdit->setText(QStringLiteral("Пользователь"));
   m_portSpin = new QSpinBox(this);
   m_portSpin->setRange(1024, 65535);
   m_portSpin->setValue(Protocol::kDefaultChatPort);
   m_startBtn = new QPushButton(QStringLiteral("Запустить"), this);
   m_stopBtn = new QPushButton(QStringLiteral("Остановить"), this);
   settingsRow->addWidget(new QLabel(QStringLiteral("Имя:"), this));
   settingsRow->addWidget(m_nameEdit, 1);
   settingsRow->addWidget(new QLabel(QStringLiteral("Порт чата:"), this));
   settingsRow->addWidget(m_portSpin);
   settingsRow->addWidget(m_startBtn);
   settingsRow->addWidget(m_stopBtn);
   m_rootLayout->addLayout(settingsRow);

   m_addressLabel = new QLabel(this);
   m_addressLabel->setWordWrap(true);
   m_rootLayout->addWidget(m_addressLabel);

   auto *splitter = new QSplitter(Qt::Horizontal, this);

   m_incoming = new QTextEdit(this);
   m_incoming->setReadOnly(true);
   m_incoming->setPlaceholderText(QStringLiteral("Входящие сообщения"));
   splitter->addWidget(m_incoming);

   m_outgoing = new QTextEdit(this);
   m_outgoing->setReadOnly(true);
   m_outgoing->setPlaceholderText(QStringLiteral("Отправленные сообщения"));
   splitter->addWidget(m_outgoing);

    auto *peerPanel = new QWidget(this);
    auto *peerLayout = new QVBoxLayout(peerPanel);
    peerLayout->setContentsMargins(0, 0, 0, 0);
    peerLayout->addWidget(new QLabel(QStringLiteral("Соседи в сети"),
peerPanel));
    m_peers = new QListWidget(peerPanel);
    peerLayout->addWidget(m_peers, 1);
    m_discoverBtn = new QPushButton(QStringLiteral("Найти соседей"), peerPanel);
    peerLayout->addWidget(m_discoverBtn);
    splitter->addWidget(peerPanel);

   splitter->setStretchFactor(0, 2);
   splitter->setStretchFactor(1, 2);
   splitter->setStretchFactor(2, 1);
   m_rootLayout->addWidget(splitter, 1);

   auto *targetRow = new QHBoxLayout();
   m_targetAddress = new QLineEdit(this);
   m_targetAddress->setPlaceholderText(QStringLiteral("IP адресата"));
   m_targetPort = new QSpinBox(this);
   m_targetPort->setRange(1024, 65535);
   m_targetPort->setValue(Protocol::kDefaultChatPort);
   m_ackCheck = new QCheckBox(QStringLiteral("Подтверждать доставку"), this);
   m_ackCheck->setChecked(true);
   targetRow->addWidget(new QLabel(QStringLiteral("Адресат:"), this));
   targetRow->addWidget(m_targetAddress, 1);
   targetRow->addWidget(new QLabel(QStringLiteral("Порт:"), this));
   targetRow->addWidget(m_targetPort);
   targetRow->addWidget(m_ackCheck);
   m_rootLayout->addLayout(targetRow);

   auto *sendRow = new QHBoxLayout();
   m_messageEdit = new QLineEdit(this);
   m_messageEdit->setPlaceholderText(QStringLiteral("Текст сообщения"));
   m_sendBtn = new QPushButton(QStringLiteral("Отправить"), this);
   sendRow->addWidget(m_messageEdit, 1);
   sendRow->addWidget(m_sendBtn);
   m_rootLayout->addLayout(sendRow);

   m_status = new QLabel(this);
   m_status->setWordWrap(true);
   m_rootLayout->addWidget(m_status);

   m_log = new QPlainTextEdit(this);
   m_log->setReadOnly(true);
   m_log->setMaximumHeight(150);
   m_rootLayout->addWidget(m_log);

    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::startNetwork);
    connect(m_stopBtn, &QPushButton::clicked, this, &MainWindow::stopNetwork);
    connect(m_discoverBtn, &QPushButton::clicked, this,
&MainWindow::discoverPeers);
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::sendText);
    connect(m_messageEdit, &QLineEdit::returnPressed, this,
&MainWindow::sendText);
    connect(m_peers, &QListWidget::itemSelectionChanged, this,
&MainWindow::selectPeer);
}

void MainWindow::log(const QString &line)
{
    const QString stamped = QStringLiteral("%1 %2")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")),
line);
    if (m_log)
        m_log->appendPlainText(stamped);
    qDebug().noquote() << stamped;
}
void MainWindow::setRunningUi(bool running)
{
    m_startBtn->setEnabled(!running);
    m_stopBtn->setEnabled(running);
    m_nameEdit->setEnabled(!running);
    m_portSpin->setEnabled(!running);
    m_sendBtn->setEnabled(running);
    m_discoverBtn->setEnabled(running);
    m_status->setText(running
        ? QStringLiteral("Сеть запущена, порт %1").arg(m_chat ? m_chat->chatPort() : 0)
        : QStringLiteral("Сеть остановлена"));
}

void MainWindow::startNetwork()
{
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Имя"), QStringLiteral("Укажите имя пользователя"));
        return;
    }

    QString problem;
    if (!m_chat->start(name, quint16(m_portSpin->value()), &problem)) {
        log(QStringLiteral("[ERROR] %1").arg(problem));
        QMessageBox::warning(this, QStringLiteral("Запуск сети"), problem);
        setRunningUi(false);
        return;
    }
    setRunningUi(true);
    m_ackTimer->start();
}

void MainWindow::stopNetwork()
{
    m_chat->stop();
    m_ackTimer->stop();
    m_pendingAcks.clear();
    m_peerById.clear();
    m_peers->clear();
    setRunningUi(false);
    log(QStringLiteral("[STOP] сокеты закрыты"));
}

void MainWindow::discoverPeers()
{
    m_chat->discover();
}

void MainWindow::selectPeer()
{
    const auto items = m_peers->selectedItems();
    if (items.isEmpty())
        return;
    const QString id = items.first()->data(Qt::UserRole).toString();
    const auto it = m_peerById.constFind(id);
    if (it == m_peerById.constEnd())
        return;
    m_targetAddress->setText(it->address.toString());
    m_targetPort->setValue(it->port);
}

void MainWindow::sendText()
{
    if (!m_chat->isRunning()) {
        QMessageBox::warning(this, QStringLiteral("Сеть"),
QStringLiteral("Сначала запустите сеть"));
        return;
    }

    QHostAddress address;
    if (!address.setAddress(m_targetAddress->text().trimmed()) || address.protocol() != QAbstractSocket::IPv4Protocol) {
        QMessageBox::warning(this, QStringLiteral("Адрес"),
                             QStringLiteral("Неверный IP-адрес получателя"));
        return;
    }

    const QString text = m_messageEdit->text();
    QString problem;
    const QString messageId = m_chat->sendMessage(address, quint16(m_targetPort->value()),
                                                  text, m_ackCheck->isChecked(),
&problem);
    if (messageId.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Отправка"), problem);
        return;
    }

    m_outgoing->append(QStringLiteral("%1 → %2:%3 %4")
                       .arg(QDateTime::currentDateTime().toString(QStringLiteral(
"HH:mm:ss")),
                            address.toString())
                       .arg(m_targetPort->value())
                       .arg(text));
    m_messageEdit->clear();
    if (m_ackCheck->isChecked()) {
        m_pendingAcks.insert(messageId, QDateTime::currentMSecsSinceEpoch());
        m_outgoing->append(QStringLiteral("    ожидание подтверждения…"));
    }
}

void MainWindow::onMessageReceived(const QString &fromName, const QString &text,
                                   const QHostAddress &sender, quint16
senderPort,
                                   const QString &messageId)
{
    Q_UNUSED(messageId)
    m_incoming->append(QStringLiteral("%1 ← %2 (%3:%4) %5")
                       .arg(QDateTime::currentDateTime().toString(QStringLiteral(
"HH:mm:ss")),
                            fromName, sender.toString())
                       .arg(senderPort)
                       .arg(text));
}

void MainWindow::onPeerFound(const QString &id, const QString &name,
                             const QHostAddress &address, quint16 port)
{
    const bool known = m_peerById.contains(id);
    m_peerById.insert(id, Peer{name, address, port});

    if (!known) {
        auto *item = new QListWidgetItem(QStringLiteral("%1 – %2:%3").arg(name,
address.toString()).arg(port),
                                         m_peers);
        item->setData(Qt::UserRole, id);
        log(QStringLiteral("[PEER] обнаружен %1").arg(name));
    }
}

void MainWindow::onPeerLeft(const QString &id, const QString &name)
{
    m_peerById.remove(id);
    for (int i = 0; i < m_peers->count(); ++i) {
        if (m_peers->item(i)->data(Qt::UserRole).toString() == id) {
            delete m_peers->takeItem(i);
            break;
        }
    }
    log(QStringLiteral("[PEER] %1 вышел из сети").arg(name));
}
void MainWindow::onDeliveryConfirmed(const QString &messageId)
{
    if (m_pendingAcks.remove(messageId) > 0)
        m_outgoing->append(QStringLiteral("    доставлено"));
}

void MainWindow::checkPendingAcks()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QList<QString> expired;
    for (auto it = m_pendingAcks.constBegin(); it != m_pendingAcks.constEnd();
++it) {
        if (now - it.value() > 3000)
            expired << it.key();
    }
    for (const QString &id : expired) {
        m_pendingAcks.remove(id);
        m_outgoing->append(QStringLiteral("    не доставлено: подтверждение не получено"));
        log(QStringLiteral("[TIMEOUT] нет подтверждения по сообщению %1").arg(id.left(8)));
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_chat->stop();          // внутри отправляется прощание
    event->accept();
}
