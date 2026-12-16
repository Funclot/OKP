#include "logger.h"
#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QStandardPaths>
#include <cstdio>

namespace {
QMutex mutex;
QFile file;
QString logPath;
QtMessageHandler previous = nullptr;
void handle(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const char *level = "DEBUG";
    switch (type) {
    case QtDebugMsg: break;
    case QtInfoMsg: level = "INFO"; break;
    case QtWarningMsg: level = "WARN"; break;
    case QtCriticalMsg: level = "ERROR"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    const auto line = QStringLiteral("%1 [%2] %3:%4 (%5) %6\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs),
             QString::fromLatin1(level),
             context.file ? QFileInfo(QString::fromUtf8(context.file)).fileName() : QStringLiteral("-"))
        .arg(context.line)
        .arg(QString::fromUtf8(context.function ? context.function : "-"), message).toUtf8();
    QMutexLocker lock(&mutex);
    if (file.isOpen() && file.size() + line.size() > 1024 * 1024) {
        file.close();
        const QString rotated = logPath + ".1";
        if ((!QFile::exists(rotated) || QFile::remove(rotated)) && QFile::exists(logPath))
            QFile::rename(logPath, rotated);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
            std::fputs("Could not reopen app.log after rotation.\n", stderr);
    }
    if (file.isOpen()) {
        file.write(line);
        file.flush();
    }
    std::fwrite(line.constData(), 1, line.size(), stderr);
    std::fflush(stderr);
}
}

bool Logger::install()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    logPath = QDir(folder).filePath("app.log");
    if (folder.isEmpty() || !QDir().mkpath(folder))
        return false;
    file.setFileName(logPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        return false;
    previous = qInstallMessageHandler(handle);
    return true;
}

QString Logger::path() { return logPath; }

void Logger::shutdown()
{
    qInstallMessageHandler(previous);
    QMutexLocker lock(&mutex);
    file.close();
}
