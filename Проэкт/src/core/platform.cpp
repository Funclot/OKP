#include "platform.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QRegularExpression>
#include <QSysInfo>
#include <QSystemTrayIcon>
#include <cstdio>
#if defined(Q_OS_LINUX) && defined(CURRENCY_HAS_DBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

namespace {
constexpr int MAX_LOG_TEXT_LENGTH = 4096;
#if defined(Q_OS_LINUX) && defined(CURRENCY_HAS_DBUS)
constexpr int DBUS_REPLY_TIMEOUT_MS = 1500;
constexpr int NOTIFICATION_DISPLAY_MS = 4000;
#endif
// Сериализует записи из GUI и фонового потока в одном журнале.
struct LogState {
    QMutex mutex;
    QString path;
};
LogState &logState()
{
    static LogState state;
    return state;
}
// Keep untrusted network and file text in one bounded line of the application log.
QString cleanLogText(QString text)
{
    text.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]+")), QStringLiteral(" "));
    return text.left(MAX_LOG_TEXT_LENGTH);
}
// Подключается как единый Qt handler; сохраняет уровень, время и текст.
void logMessage(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    const char *level = "INFO";
    switch (type) {
    case QtDebugMsg: level = "DEBUG"; break;
    case QtInfoMsg: break;
    case QtWarningMsg: level = "WARNING"; break;
    case QtCriticalMsg: level = "CRITICAL"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    const QByteArray line = (QStringLiteral("[%1] [%2] %3\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
             QString::fromLatin1(level), cleanLogText(message))).toUtf8();
    LogState &state = logState();
    QMutexLocker lock(&state.mutex);
    QFile file(state.path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append)) file.write(line);
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stderr);
    std::fflush(stderr);
}
}

// Set the destination before installing the process-wide Qt handler.
void installCurrencyLogging(const QString &appData)
{
    {
        auto &state = logState();
        QMutexLocker lock(&state.mutex);
        state.path = QDir(appData).filePath(QStringLiteral("log.txt"));
    }
    qInstallMessageHandler(logMessage);
    qInfo().noquote() << QStringLiteral("Журнал:") << QDir(appData).filePath(QStringLiteral("log.txt"));
}

QString currencyPlatformSummary(const QString &appData)
{
    return QStringLiteral("ОС: %1\nКаталог данных: %2\nРазделитель пути: %3\nФайлы обмена и журнал: UTF-8")
        .arg(QSysInfo::prettyProductName(), QDir::toNativeSeparators(appData), QString(QDir::separator()));
}

// Отправляет через платформенное API; при его отсутствии пишет в журнал.
bool currencyNotify(const QString &title, const QString &message, QSystemTrayIcon *tray)
{
#if defined(Q_OS_WIN)
    if (tray && QSystemTrayIcon::isSystemTrayAvailable() && QSystemTrayIcon::supportsMessages()) {
        tray->show();
        tray->showMessage(title, message, QSystemTrayIcon::Information);
        return true;
    }
#elif defined(Q_OS_LINUX) && defined(CURRENCY_HAS_DBUS)
    Q_UNUSED(tray);
    const auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        QDBusInterface service(QStringLiteral("org.freedesktop.Notifications"),
             QStringLiteral("/org/freedesktop/Notifications"),
             QStringLiteral("org.freedesktop.Notifications"), bus);
        service.setTimeout(DBUS_REPLY_TIMEOUT_MS);
        if (service.isValid()) {
            const QDBusReply<uint> result = service.call(QStringLiteral("Notify"),
                QCoreApplication::applicationName(), QVariant::fromValue(uint{0}), QString(),
                title, message, QStringList(), QVariantMap(), NOTIFICATION_DISPLAY_MS);
            if (result.isValid()) return true;
        }
    }
#else
    Q_UNUSED(tray);
#endif
    qInfo().noquote() << title << ':' << message;
    return false;
}
