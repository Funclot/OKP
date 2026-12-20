#include "projectui.h"
#include "udpsync.h"
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QTextEdit>

// Связывает сообщения, соседей и получение курса с временным диалогом.
namespace {
constexpr int UDP_DIALOG_WIDTH = 510;
constexpr int UDP_DIALOG_HEIGHT = 420;
constexpr int MIN_USER_PORT = 1024;
constexpr int MAX_PORT = 65535;
constexpr int DEFAULT_REMOTE_PORT = 45456;
constexpr int PEER_PORT_ROLE = Qt::UserRole + 1;
constexpr int RATE_DISPLAY_SIGNIFICANT_DIGITS = 10;
}

// Run a scoped UDP session and import a quote only after validating its exchange payload.
bool showProjectUdp(QWidget *parent, ProjectUdpSync &sync, Rates &rates, const Rate &rate)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QObject::tr("Обмен по UDP"));
    dialog.resize(UDP_DIALOG_WIDTH, UDP_DIALOG_HEIGHT);
    auto *form = new QFormLayout(&dialog);
    auto *localPort = new QSpinBox(&dialog);
    auto *remotePort = new QSpinBox(&dialog);
    for (auto *port : {localPort, remotePort}) port->setRange(MIN_USER_PORT, MAX_PORT);
    localPort->setValue(ProjectUdpSync::DEFAULT_MESSAGE_PORT);
    remotePort->setValue(DEFAULT_REMOTE_PORT);
    auto *address = new QLineEdit(QStringLiteral("127.0.0.1"), &dialog);
    auto *peers = new QComboBox(&dialog);
    auto *message = new QLineEdit(&dialog);
    message->setMaxLength(ProjectUdpSync::MAX_MESSAGE_LENGTH);
    auto *events = new QTextEdit(&dialog);
    events->setReadOnly(true);
    auto *start = new QPushButton(QObject::tr("Запустить UDP"), &dialog);
    auto *scan = new QPushButton(QObject::tr("Найти соседей"), &dialog);
    auto *send = new QPushButton(QObject::tr("Отправить сообщение"), &dialog);
    Rate receivedRate;
    bool changed = false;
    const QString prefix = QStringLiteral("CURRENCY_RATE:");
    auto *acceptRate = new QPushButton(QObject::tr("Принять полученный курс"), &dialog);
    acceptRate->setEnabled(false);
    auto *sendRate = new QPushButton(QObject::tr("Отправить выбранный курс"), &dialog);
    sendRate->setEnabled(rate.date.isValid() && rate.value > 0);
    form->addRow(QObject::tr("Локальный порт:"), localPort);
    form->addRow(start, scan);
    form->addRow(QObject::tr("Найденные соседи:"), peers);
    form->addRow(QObject::tr("Адрес получателя:"), address);
    form->addRow(QObject::tr("Порт получателя:"), remotePort);
    form->addRow(QObject::tr("Сообщение:"), message);
    form->addRow(send, sendRate);
    form->addRow(acceptRate);
    form->addRow(events);

    QObject::connect(&sync, &ProjectUdpSync::peerDiscovered, &dialog,
        [peers,address,remotePort](const QHostAddress &host, quint16 port) {
            const QString label = QStringLiteral("%1:%2").arg(host.toString()).arg(port);
            if (peers->findText(label) >= 0) return;
            const QSignalBlocker blocker(peers);
            peers->addItem(label, host.toString());
            peers->setItemData(peers->count()-1, port, PEER_PORT_ROLE);
            if (peers->count() == 1) {
                address->setText(host.toString());
                remotePort->setValue(port);
            }
        });
    QObject::connect(&sync, &ProjectUdpSync::peerLeft, &dialog,
        [peers](const QHostAddress &host, quint16 port) {
            const int index = peers->findText(QStringLiteral("%1:%2").arg(host.toString()).arg(port));
            if (index >= 0) peers->removeItem(index);
        });
    QObject::connect(peers, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
        [peers,address,remotePort](int index) {
            if (index < 0) return;
            address->setText(peers->itemData(index).toString());
            remotePort->setValue(peers->itemData(index, PEER_PORT_ROLE).toInt());
        });
    QObject::connect(&sync, &ProjectUdpSync::messageReceived, &dialog,
        [&](const QString &text) {
            if (!text.startsWith(prefix)) {
                events->append(QObject::tr("Входящее: %1").arg(text.toHtmlEscaped()));
                return;
            }
            QList<Rate> incoming;
            if (!readJson(text.mid(prefix.size()).toUtf8(), incoming) || incoming.size() != 1) {
                events->append(QObject::tr("Некорректный пакет курса."));
                return;
            }
            receivedRate = incoming.first();
            receivedRate.source = QObject::tr("UDP");
            acceptRate->setEnabled(true);
            events->append(QObject::tr("Получен курс %1 за %2: %3 RUB за единицу.")
                .arg(receivedRate.code,dateText(receivedRate.date),QString::number(receivedRate.value,'g',RATE_DISPLAY_SIGNIFICANT_DIGITS)));
        });
    QObject::connect(acceptRate, &QPushButton::clicked, &dialog, [&] {
        if (!valid(receivedRate)) return;
        if (rates.exists(receivedRate) &&
            QMessageBox::question(&dialog, QObject::tr("Заменить курс?"),
                QObject::tr("Курс с таким кодом и датой уже есть. Заменить?")) != QMessageBox::Yes) return;
        if (!rates.put(receivedRate)) {
            QMessageBox::warning(&dialog, QObject::tr("SQLite"), rates.error());
            return;
        }
        changed = true;
        acceptRate->setEnabled(false);
        events->append(QObject::tr("Курс сохранён в SQLite."));
    });
    QObject::connect(&sync, &ProjectUdpSync::errorOccurred, &dialog,
        [events](const QString &error) { events->append(QObject::tr("Ошибка: %1").arg(error.toHtmlEscaped())); });
    QObject::connect(start, &QPushButton::clicked, &dialog, [&] {
        sync.stop();
        peers->clear();
        if (sync.start(quint16(localPort->value())))
            events->append(QObject::tr("UDP запущен на порту %1.").arg(localPort->value()));
    });
    QObject::connect(scan, &QPushButton::clicked, &dialog, [&] { sync.broadcastHello(); });
    const auto transmit = [&](const QString &text) {
        const QHostAddress host(address->text().trimmed());
        if (host.isNull() || text.trimmed().isEmpty()) {
            events->append(QObject::tr("Укажите IP-адрес и непустое сообщение."));
            return;
        }
        if (sync.sendMessage(host, quint16(remotePort->value()), text))
            events->append(text.startsWith(prefix) ? QObject::tr("Курс отправлен.")
                : QObject::tr("Отправлено: %1").arg(text.toHtmlEscaped()));
    };
    QObject::connect(send, &QPushButton::clicked, &dialog, [&] { transmit(message->text()); });
    QObject::connect(sendRate, &QPushButton::clicked, &dialog, [&] {
        transmit(prefix + QString::fromUtf8(makeJson({rate})));
    });
    dialog.exec();
    sync.stop();
    return changed;
}
