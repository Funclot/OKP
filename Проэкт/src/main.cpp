#include "window.h"
#include "platform.h"
#include <QApplication>
#include <QAction>
#include <QDateEdit>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QMessageBox>
#include <QPixmap>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QIcon>
#include <QTemporaryDir>
#include <QTimer>
#include <cmath>

namespace {
constexpr int LIVE_API_CHECK_TIMEOUT_MS = 22000;
constexpr int LIVE_API_POLL_MS = 150;
constexpr int CHART_PREVIEW_HISTORY_DAYS = 7;
constexpr int PREVIEW_FONT_POINTS = 10;
constexpr int GUI_CHECK_DELAY_MS = 240;
constexpr int NOTIFICATION_CHECK_EXIT_MS = 5000;
}

// Smoke-test storage, parsing and conversion against an isolated temporary database.
static int check(Rates &rates)
{
    const QByteArray example = "<?xml version=\"1.0\" encoding=\"windows-1251\"?>"
        "<ValCurs Date=\"01.02.2024\"><Valute><CharCode>JPY</CharCode>"
        "<Nominal>100</Nominal><Value>63,2500</Value></Valute></ValCurs>";
    const auto parsed = readCbr(example);
    QList<Rate> restored;
    const Rate manual{QDate::currentDate(), QStringLiteral("CNY"), 12.5, QStringLiteral("Вручную")};
    const bool ok = rates.list().isEmpty()
        && rates.archiveDemo() && rates.list().isEmpty()
        && rates.save(demoRates()) && rates.put(manual)
        && parsed.size() == 1 && std::abs(parsed.first().value - 0.6325) < 0.00001
        && rates.save(parsed) && rates.archiveDemo() && rates.archiveDemo()
        && rates.list().size() == 2 && rates.exists(manual)
        && rates.latest(QStringLiteral("USD"), QDate::currentDate()).value == 0
        && rates.latest(QStringLiteral("JPY"), QDate::currentDate()).value > 0
        && readJson(makeJson(rates.list()), restored) && restored.size() == 2
        && !readJson(QByteArray("[{}]"), restored)
        && rates.erase(parsed.first()) && !rates.exists(parsed.first());
    qInfo().noquote() << (ok ? "PASS: SQLite, rates, XML, JSON and delete" : "FAIL");
    return ok ? 0 : 1;
}

// Choose between normal use, offline smoke tests and isolated live API checks.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Currency"));
    app.setOrganizationName(QStringLiteral("CourseQt"));
    const QStringList args = app.arguments();
    // Probe the OS notification path without opening or modifying user data.
    if (args.contains(QStringLiteral("--check-notification"))) {
        QSystemTrayIcon tray(QIcon(QStringLiteral(":/icons/load.svg")));
        QTimer::singleShot(0, &app, [&app, &tray] {
            const bool nativeAccepted = currencyNotify(QStringLiteral("Конвертер валют"),
                QStringLiteral("Проверка уведомления"), &tray);
            qInfo().noquote() << (nativeAccepted ? "Notification requested through OS" : "Notification fallback: log");
            QTimer::singleShot(nativeAccepted ? NOTIFICATION_CHECK_EXIT_MS : 0, &app, &QCoreApplication::quit);
        });
        return app.exec();
    }
    const bool test = args.contains(QStringLiteral("--check"));
    const int preview = args.indexOf(QStringLiteral("--preview"));
    const bool checkCbr = args.contains(QStringLiteral("--check-cbr"));
    const bool checkJsonApi = args.contains(QStringLiteral("--check-json-api"));
    const bool onlineCheck = checkCbr || checkJsonApi;
    const bool temporary = test || onlineCheck || preview >= 0;
    const QString previewFont = qEnvironmentVariable("CURRENCY_PREVIEW_FONT");
    if (temporary && !previewFont.isEmpty()) {
        const int font = QFontDatabase::addApplicationFont(previewFont);
        const auto names = QFontDatabase::applicationFontFamilies(font);
        if (!names.isEmpty()) app.setFont(QFont(names.first(),PREVIEW_FONT_POINTS));
    }
    QTemporaryDir temp;
    const QString dir = temporary ? temp.path()
        : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString databasePath = QDir(dir).filePath(QStringLiteral("rates.sqlite"));
    const bool restoringBackup = !temporary && !QFile::exists(databasePath);
    Rates rates;
    if (dir.isEmpty() || !QDir().mkpath(dir) || !rates.open(databasePath)) {
        if (temporary) qCritical().noquote() << rates.error();
        else QMessageBox::critical(nullptr, QStringLiteral("Ошибка SQLite"), rates.error());
        return 1;
    }
    if (test) return check(rates);
    if ((preview >= 0 && !onlineCheck && !rates.save(demoRates())) ||
        (!temporary && !rates.archiveDemo())) {
        if (temporary) qCritical().noquote() << rates.error();
        else QMessageBox::critical(nullptr, QStringLiteral("Ошибка SQLite"), rates.error());
        return 1;
    }
    // Существующая SQLite — источник истины, более старый JSON не перезаписывает её.
    if (restoringBackup) {
        QFile json(QDir(dir).filePath(QStringLiteral("rates.json")));
        if (json.exists()) {
            QList<Rate> stored;
            if (!json.open(QIODevice::ReadOnly) || !readJson(json.readAll(), stored, true))
                QMessageBox::warning(nullptr, QStringLiteral("Хранилище"), QStringLiteral("Не удалось прочитать rates.json. Используется кэш SQLite."));
            else if (!rates.save(stored) || !rates.archiveDemo())
                QMessageBox::warning(nullptr, QStringLiteral("Хранилище"), rates.error());
        }
    }
    if (!temporary) installCurrencyLogging(dir);
    Window window(rates, dir, temporary);
    window.show();
    if (onlineCheck) {
        auto *action = window.findChild<QAction *>(checkJsonApi ? QStringLiteral("loadJsonCbr") : QStringLiteral("loadCbr"));
        const QString expectedSource = checkJsonApi ? QStringLiteral("cbr-xml-daily.ru (JSON)") : QStringLiteral("ЦБ РФ");
        if (!action) return 1;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, &window, [&app,&rates,&window,action,preview,&args,expectedSource,checkJsonApi,second = false]() mutable {
            for (const Rate &rate : rates.list())
                if (rate.source == expectedSource) {
                    if (!checkJsonApi && preview >= 0 && args.size() > preview + 1) {
                        auto *date = window.findChild<QDateEdit *>();
                        const auto list = rates.list(rate.code);
                        if (!second && date) {
                            second = true;
                            date->setDate(QDate::currentDate().addDays(-CHART_PREVIEW_HISTORY_DAYS));
                            action->trigger();
                            return;
                        }
                        if (list.size() < 2) continue;
                        if (date) date->setDate(QDate::currentDate());
                        app.exit(window.grab().save(args.at(preview + 1)) ? 0 : 1);
                    } else {
                        qInfo().noquote() << "PASS:" << expectedSource << dateText(rate.date) << rates.list().size();
                        app.exit(0);
                    }
                    return;
                }
        });
        poll.start(LIVE_API_POLL_MS);
        QTimer::singleShot(LIVE_API_CHECK_TIMEOUT_MS, &app, [&app] { app.exit(2); });
        QTimer::singleShot(0, action, &QAction::trigger);
        return app.exec();
    }
    if (preview >= 0 && args.size() > preview + 1)
        QTimer::singleShot(GUI_CHECK_DELAY_MS, &window, [&app, &window, &args, preview] {
            app.exit(window.grab().save(args.at(preview+1)) ? 0 : 1);
        });
    return app.exec();
}
