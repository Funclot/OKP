#pragma once

#include <QObject>
#include <QString>
#include <QSystemTrayIcon>

class PlatformServices : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    static QString platformName();
    static QString paths();
    static QString encodings();
    bool trayAvailable() const { return tray_ && tray_->isVisible(); }
    void initTray();
    void notify(const QString &title, const QString &text);
signals:
    void restoreRequested();
    void quitRequested();
    void logLine(const QString &text);
private:
    QSystemTrayIcon *tray_ = nullptr;
    void consoleNotification(const QString &title, const QString &text, const QString &reason);
};
