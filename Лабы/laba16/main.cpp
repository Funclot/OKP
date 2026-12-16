#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QIcon>
#include <QLibraryInfo>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSslSocket>
#include <QTextEdit>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include "ui_aboutdialog.h"

struct Check { QStringList details; bool ok = true; };
static Check checkEnvironment() {
    Check c;
    auto line = [&](const QString &s) { c.details.append(s); };
    auto result = [&](bool ok, const QString &s) {
        c.ok &= ok;
        line((ok ? QStringLiteral("ОК: ") : QStringLiteral("ОТКАЗ: ")) + s);
    };
    line(QStringLiteral("Qt во время работы: %1; при сборке: %2").arg(qVersion(), QT_VERSION_STR));
    line(QStringLiteral("Каталог приложения: %1").arg(QCoreApplication::applicationDirPath()));
    line(QStringLiteral("Пути поиска плагинов: %1").arg(QCoreApplication::libraryPaths().join("; ")));
    line(QStringLiteral("Путь Qt к плагинам: %1").arg(QLibraryInfo::path(QLibraryInfo::PluginsPath)));
    line(QStringLiteral("Драйверы SQL: %1").arg(QSqlDatabase::drivers().join(", ")));
    const QString conn = QStringLiteral("deploy_check");
    if (QSqlDatabase::isDriverAvailable("QSQLITE")) {
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", conn);
            db.setDatabaseName(":memory:");
            if (!db.open()) {
                result(false, db.lastError().text());
            } else {
                QSqlQuery q(db);
                const bool valid = q.exec("CREATE TABLE probe (id INTEGER PRIMARY KEY, name TEXT)") &&
                    q.exec("INSERT INTO probe(name) VALUES ('one'), ('two')") &&
                    q.exec("SELECT COUNT(*) FROM probe") && q.next() && q.value(0).toInt() == 2;
                result(valid, valid ? QStringLiteral("SQLite: 2 строки в пробной таблице") : q.lastError().text());
            }
        }
        QSqlDatabase::removeDatabase(conn);
    } else result(false, QStringLiteral("Нет драйвера SQLite"));
    QNetworkAccessManager net;
    const auto schemes = net.supportedSchemes();
    result(QSslSocket::supportsSsl() && schemes.contains("https"), QStringLiteral("TLS: %1; схемы: %2")
        .arg(QSslSocket::sslLibraryVersionString(), schemes.join(", ")));
    const QIcon icon(":/icons/app.svg");
    result(!icon.pixmap(32,32).isNull() && QSvgRenderer(QStringLiteral(":/icons/app.svg")).isValid(),
        QStringLiteral("Значок из ресурсов"));
    QFile f(":/text/about.txt");
    const auto data = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    result(!data.isEmpty(), QStringLiteral("Текст из ресурсов: %1 байт").arg(data.size()));
    return c;
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("DeployDemo");
    app.setApplicationVersion("1.0.0");
    app.setWindowIcon(QIcon(":/icons/app.svg"));
    const auto args = app.arguments();
    const auto checkFlag = args.indexOf("--check");
    if (checkFlag >= 0) {
        if (checkFlag + 1 >= args.size()) return 2;
        QFile output(args.at(checkFlag + 1));
        if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) return 2;
        const auto check = checkEnvironment();
        const auto report = (check.details.join('\n') + '\n').toUtf8();
        return output.write(report) == report.size() ? (check.ok ? 0 : 1) : 2;
    }
    QWidget window;
    window.setWindowTitle(QStringLiteral("DeployDemo: проверка развёртывания"));
    window.resize(760, 420);
    auto *layout = new QVBoxLayout(&window);
    auto *buttons = new QHBoxLayout;
    auto *run = new QPushButton(QStringLiteral("Проверить окружение"));
    auto *about = new QPushButton(QStringLiteral("О программе"));
    auto *report = new QTextEdit;
    report->setReadOnly(true);
    buttons->addWidget(run);
    buttons->addWidget(about);
    buttons->addStretch();
    layout->addLayout(buttons);
    layout->addWidget(report);
    QObject::connect(run, &QPushButton::clicked, &window, [=] {
        report->setPlainText(checkEnvironment().details.join('\n'));
    });
    QObject::connect(about, &QPushButton::clicked, &window, [&] {
        QDialog dialog(&window);
        Ui::AboutDialog ui;
        ui.setupUi(&dialog);
        QFile f(":/text/about.txt");
        ui.textLabel->setText(f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QStringLiteral("Ресурс не найден"));
        QObject::connect(ui.closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.exec();
    });
    window.show();
    return app.exec();
}
