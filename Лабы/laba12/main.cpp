#include <QApplication>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("UdpChat"));

    MainWindow window;
    window.show();

    // Цикл событий обязателен: сигнал готовности сокета доставляется через него.
    return app.exec();
}
