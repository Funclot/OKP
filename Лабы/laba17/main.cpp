#include "platformservices.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QShortcut>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSysInfo>
#include <QVBoxLayout>

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(PlatformServices &services) : services_(services)
    {
        setWindowTitle(QStringLiteral("ЛР №17 — Адаптация под две ОС"));
        resize(820, 515);
        auto *box = new QWidget(this);
        auto *layout = new QVBoxLayout(box);
        layout->addWidget(new QLabel(QStringLiteral("Платформа: %1   |   %2   |   %3")
            .arg(PlatformServices::platformName(), QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture()), box));
        auto *buttons = new QHBoxLayout;
        layout->addLayout(buttons);
        auto add = [this, buttons, box](const QString &label, auto action) {
            auto *b = new QPushButton(label, box);
            buttons->addWidget(b);
            connect(b, &QPushButton::clicked, this, action);
        };
        add(QStringLiteral("Пути"), [this] { report(PlatformServices::paths()); });
        add(QStringLiteral("Кодировки"), [this] { report(PlatformServices::encodings()); });
        add(QStringLiteral("Уведомление"), [this] {
            services_.notify(QStringLiteral("PlatformDemo"), QStringLiteral("Уведомление на %1").arg(PlatformServices::platformName()));
        });
        add(QStringLiteral("В трей"), [this] { hideToTray(); });
        add(QStringLiteral("Клавиши"), [this] {
            QFile file(QStringLiteral(":/text/hotkeys.txt"));
            QString message = file.open(QIODevice::ReadOnly)
                ? QString::fromUtf8(file.readAll()) : QStringLiteral("Справка не найдена.");
            message += QStringLiteral("\nСохранение: %1").arg(QKeySequence(QKeySequence::Save).toString(QKeySequence::NativeText));
            QMessageBox::information(this, QStringLiteral("Горячие клавиши"), message);
        });
        add(QStringLiteral("Сохранить"), [this] { saveReport(); });
        trayOnClose_ = new QCheckBox(QStringLiteral("При закрытии сворачивать в трей"), box);
        trayOnClose_->setChecked(true);
        layout->addWidget(trayOnClose_);
        journal_ = new QPlainTextEdit(box);
        journal_->setReadOnly(true);
        layout->addWidget(journal_, 1);
        setCentralWidget(box);
        auto *shortcut = new QShortcut(QKeySequence(QKeySequence::Save), this);
        connect(shortcut, &QShortcut::activated, this, [this] { saveReport(); });
        connect(&services_, &PlatformServices::logLine, this, [this](const QString &s) { report(s); });
        connect(&services_, &PlatformServices::restoreRequested, this, [this] { showNormal(); raise(); activateWindow(); });
        connect(&services_, &PlatformServices::quitRequested, this, [this] { forceQuit_ = true; close(); });
        report(QStringLiteral("Запуск на %1.").arg(PlatformServices::platformName()));
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (!forceQuit_ && trayOnClose_->isChecked() && services_.trayAvailable()) {
            hideToTray();
            event->ignore();
            return;
        }
        event->accept();
    }

private:
    PlatformServices &services_;
    QPlainTextEdit *journal_ = nullptr;
    QCheckBox *trayOnClose_ = nullptr;
    bool forceQuit_ = false;

    void report(const QString &s)
    {
        journal_->appendPlainText(QStringLiteral("[%1] %2").arg(QTime::currentTime().toString("HH:mm:ss"), s));
        statusBar()->showMessage(s.section(QLatin1Char('\n'), 0, 0), 3500);
    }

    void hideToTray()
    {
        if (!services_.trayAvailable()) {
            report(QStringLiteral("Сворачивание отменено: в этой сессии нет трея."));
            return;
        }
        hide();
        services_.notify(QStringLiteral("PlatformDemo"), QStringLiteral("Окно свёрнуто в системный трей"));
    }

    void saveReport()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (dir.isEmpty() || !QDir().mkpath(dir)) {
            QMessageBox::warning(this, QStringLiteral("Сохранение"), QStringLiteral("Не удалось создать каталог данных."));
            return;
        }
        const QString path = QDir(dir).filePath(QStringLiteral("platform_report.txt"));
        QSaveFile file(path);
        const QByteArray bytes = journal_->toPlainText().toUtf8();
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
            QMessageBox::warning(this, QStringLiteral("Сохранение"), file.errorString());
            return;
        }
        report(QStringLiteral("Отчёт сохранён: %1").arg(QDir::toNativeSeparators(path)));
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("University"));
    app.setApplicationName(QStringLiteral("PlatformDemo"));
    PlatformServices services;
    MainWindow window(services);
    window.show();
    services.initTray();
    return app.exec();
}
