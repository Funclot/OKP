#include <QApplication>
#include "mainwindow.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setOrganizationName("University");
    app.setApplicationName("PhoneBook");
    MainWindow window;
    window.show();
    return app.exec();
}
