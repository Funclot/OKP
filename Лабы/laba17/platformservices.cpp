#include "platformservices.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QMenu>
#include <QStandardPaths>
#include <QStyle>
#include <QSysInfo>
#ifdef USE_DBUS_NOTIFICATIONS
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

QString PlatformServices::platformName()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#elif defined(Q_OS_UNIX)
    return QStringLiteral("Unix");
#else
    return QStringLiteral("Неизвестная платформа");
#endif
}

QString PlatformServices::paths()
{
    using P = QStandardPaths;
    auto path = [](P::StandardLocation place) { return QDir::toNativeSeparators(P::writableLocation(place)); };
    return QStringLiteral("Разделитель каталога: %1\nДанные: %2\nНастройки: %3\nВременные файлы: %4\nДокументы: %5")
        .arg(QDir::separator()).arg(path(P::AppDataLocation), path(P::AppConfigLocation),
                                   path(P::TempLocation), path(P::DocumentsLocation));
}

QString PlatformServices::encodings()
{
    const QString text = QStringLiteral("Привет, Qt!");
    return QStringLiteral("Строка: %1\nUTF-8: %2 байт (%3)\nЛокальная кодировка: %4 байт (%5)\n"
                          "Журнал сохраняется в UTF-8.")
        .arg(text).arg(text.toUtf8().size()).arg(QString::fromLatin1(text.toUtf8().toHex(' ')))
        .arg(text.toLocal8Bit().size()).arg(QString::fromLatin1(text.toLocal8Bit().toHex(' ')));
}

void PlatformServices::initTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        emit logLine(QStringLiteral("Трей недоступен в текущей сессии."));
        return;
    }
    const QIcon icon = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
    if (icon.isNull()) {
        emit logLine(QStringLiteral("Не удалось загрузить значок трея."));
        return;
    }
    tray_ = new QSystemTrayIcon(icon, this);
    tray_->setToolTip(QStringLiteral("PlatformDemo"));
    auto *menu = new QMenu;
    connect(this, &QObject::destroyed, menu, [menu] { delete menu; });
    menu->addAction(QStringLiteral("Показать окно"), this, &PlatformServices::restoreRequested);
    menu->addAction(QStringLiteral("Уведомление"), this, [this] {
        notify(QStringLiteral("PlatformDemo"), QStringLiteral("Уведомление из меню трея"));
    });
    menu->addAction(QStringLiteral("Выход"), this, &PlatformServices::quitRequested);
    tray_->setContextMenu(menu);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            emit restoreRequested();
    });
    tray_->show();
    emit logLine(QStringLiteral("Значок трея создан."));
}

void PlatformServices::consoleNotification(const QString &title, const QString &text, const QString &reason)
{
    const QString line = QStringLiteral("%1: %2 (%3; вывод в консоль)").arg(title, text, reason);
    qInfo().noquote() << line;
    emit logLine(line);
}

void PlatformServices::notify(const QString &title, const QString &text)
{
#if defined(Q_OS_WIN)
    if (trayAvailable() && QSystemTrayIcon::supportsMessages()) {
        tray_->showMessage(title, text, QSystemTrayIcon::Information, 3500);
        emit logLine(QStringLiteral("Уведомление передано системному трею."));
        return;
    }
    consoleNotification(title, text, QStringLiteral("уведомления трея недоступны"));
#elif defined(Q_OS_LINUX) && defined(USE_DBUS_NOTIFICATIONS)
    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        consoleNotification(title, text, QStringLiteral("шина сеанса недоступна"));
        return;
    }
    auto message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"), QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("Notify"));
    message.setArguments({QStringLiteral("PlatformDemo"), uint(0), QStringLiteral("dialog-information"), title,
                          text, QStringList{}, QVariantMap{}, int(3500)});
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, 4000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, title, text](auto *completed) {
        const QDBusPendingReply<uint> reply = *completed;
        if (reply.isError())
            consoleNotification(title, text, QStringLiteral("служба уведомлений недоступна"));
        else
            emit logLine(QStringLiteral("Уведомление отправлено через D-Bus."));
        completed->deleteLater();
    });
#else
    consoleNotification(title, text, QStringLiteral("нативные уведомления здесь не поддержаны"));
#endif
}
