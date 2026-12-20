#include "currencycalc.h"
#include "window.h"

#include <QAction>
#include <QApplication>
#include <QFile>
#include <limits>
#include <QDateEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QtTest>

// Проверка реальных окон и сигналов без пользовательского профиля.
class WindowTest final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QApplication::setQuitOnLastWindowClosed(false);
    }

    void conversionLimits()
    {
        QCOMPARE(convertAmount(10, 4, 2).value_or(-1), 20.0);
        QVERIFY(!convertAmount(10, 4, 0));
        QVERIFY(!convertAmount(-1, 4, 2));
        QVERIFY(!convertAmount(10, 4, std::numeric_limits<double>::quiet_NaN()));
    }

    void emptyWindowAndRapidChanges()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Rates rates;
        QVERIFY2(rates.open(directory.filePath(QStringLiteral("rates.sqlite"))), qPrintable(rates.error()));
        Window window(rates, directory.path(), true);
        window.show();
        QVERIFY(!window.windowTitle().isEmpty());
        QCOMPARE(window.menuBar()->actions().size(), 4);
        QVERIFY(!window.findChildren<QToolBar *>().isEmpty());
        QVERIFY(window.statusBar());
        auto *result = window.findChild<QLabel *>(QStringLiteral("conversionResult"));
        auto *list = window.findChild<QListView *>(QStringLiteral("rateView"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("rateSearch"));
        QVERIFY(result && list && search);
        QVERIFY(result->text().contains(QStringLiteral("Загрузите")));
        QCOMPARE(list->model()->rowCount(), 0);
        const auto buttons = window.findChildren<QPushButton *>();
        for (auto *button : buttons) {
            if (button->text() == QStringLiteral("Удалить") || button->text() == QStringLiteral("Поменять валюты местами"))
                for (int i = 0; i < 30; ++i) QTest::mouseClick(button, Qt::LeftButton);
        }
        QCOMPARE(list->model()->rowCount(), 0);
        window.resize(760, 550);
        QCoreApplication::processEvents();
        QVERIFY(window.centralWidget()->width() <= window.width());
        QVERIFY(window.close());
        QVERIFY(!window.isVisible());
    }

    void searchAndAutosave()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Rates rates;
        QVERIFY(rates.open(directory.filePath(QStringLiteral("rates.sqlite"))));
        QVERIFY(rates.put({QDate::currentDate(), QStringLiteral("USD"), 90, QStringLiteral("Вручную")}));
        QVERIFY(rates.put({QDate::currentDate(), QStringLiteral("EUR"), 100, QStringLiteral("ЦБ РФ")}));
        Window window(rates, directory.path(), true);
        window.show();
        auto *list = window.findChild<QListView *>(QStringLiteral("rateView"));
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("rateSearch"));
        auto *timer = window.findChild<QTimer *>(QStringLiteral("autosaveTimer"));
        QVERIFY(list && search && timer);
        QCOMPARE(list->model()->rowCount(), 2);
        auto *find = window.findChild<QAction *>(QStringLiteral("findRateAction"));
        QVERIFY(find);
        QVERIFY(find->shortcuts().contains(QKeySequence::Find));
        window.activateWindow();
        QCoreApplication::processEvents();
        find->trigger();
        QCOMPARE(window.focusWidget(), static_cast<QWidget *>(search));
        QTest::keyClicks(search, QStringLiteral("usd"));
        QTRY_COMPARE(list->model()->rowCount(), 1);
        QVERIFY(list->model()->index(0, 0).data().toString().contains(QStringLiteral("USD")));
        QVERIFY(timer->isActive());
        QCOMPARE(timer->interval(), 60000);
        QVERIFY(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        QVERIFY(QFile::exists(directory.filePath(QStringLiteral("rates.json"))));
        QVERIFY(window.close());
    }
};

QTEST_MAIN(WindowTest)
#include "tst_window.moc"
