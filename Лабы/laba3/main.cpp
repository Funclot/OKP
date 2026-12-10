#include <QApplication>
#include <QTimer>
#ifdef SHOW_DEMO
#include <QtLogging>
#include <cstdio>
#include <cstdlib>
#endif
#include "mainwindow.h"

#ifdef SHOW_DEMO
int runDemo(MainWindow &window, const QString &path);
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
#ifdef SHOW_DEMO
    const auto args = app.arguments();
    const bool demo = args.size() == 3 && args.at(1) == "--demo";
    if (demo) {
        qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &, const QString &text) {
            std::fprintf(stderr, "%s\n", text.toUtf8().constData());
            std::fflush(stderr);
            if (type == QtFatalMsg)
                std::abort();
        });
    }
#endif
    MainWindow window;
    window.show();
#ifdef SHOW_DEMO
    if (demo) {
        QTimer::singleShot(0, &window, [&app, &window, args] {
            app.exit(runDemo(window, args.at(2)));
        });
    }
#endif
    return app.exec();
}

