#pragma once
#include <QString>

class QSystemTrayIcon;

// Платформенные сведения, уведомления и журнал приложения.
void installCurrencyLogging(const QString &appData);
QString currencyPlatformSummary(const QString &appData);
bool currencyNotify(const QString &title, const QString &message, QSystemTrayIcon *tray = nullptr);
