#include "files.h"
#include "projectdata.h"
#include "rates.h"

#include <QFile>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QThread>
#include <QTemporaryDir>
#include <QtTest>

namespace {
Rate rate(const QString &code, double value = 2.5)
{
    return { QDate(2024, 2, 1), code, value, QStringLiteral("Вручную & проверка") };
}
}

// Verifies data normalization, SQLite transactions and exchange files in isolation.
class DataTest : public QObject {
    Q_OBJECT
private slots:
    void sqliteCrudAndDuplicate()
    {
        Rates db;
        QVERIFY2(db.open(QStringLiteral(":memory:")), qPrintable(db.error()));
        const Rate usd = rate(QStringLiteral("USD"), 90);
        Rate eur = rate(QStringLiteral("EUR"), 100);
        QVERIFY(db.put(usd));
        QVERIFY(db.put(eur));
        QVERIFY(!db.edit(usd, eur));
        QVERIFY(!db.error().isEmpty());
        QVERIFY(db.exists(usd));
        QCOMPARE(db.latest(eur.code, eur.date).value, 100.0);
        Rate edited = eur;
        edited.value = 101;
        QVERIFY(db.edit(eur, edited));
        QCOMPARE(db.latest(eur.code, eur.date).value, 101.0);
        QVERIFY(db.erase(usd));
        QVERIFY(!db.exists(usd));
    }

    void rollbackBatch()
    {
        Rates db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        const Rate usd = rate(QStringLiteral("USD"), 90);
        const Rate eur = rate(QStringLiteral("EUR"), 100);
        QVERIFY(db.put(usd));
        QVERIFY(!db.save({rate(QStringLiteral("USD"), 91), eur, rate(QStringLiteral("RUB"))}));
        QCOMPARE(db.list().size(), 1);
        QCOMPARE(db.latest(usd.code, usd.date).value, 90.0);
        QVERIFY(!db.exists(eur));
    }

    void filterAndEditTable()
    {
        Rates db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.save({rate(QStringLiteral("USD"), 90), rate(QStringLiteral("EUR"), 100)}));
        RateTableModel model(db);
        QVERIFY(model.setSearch(QStringLiteral("us")));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.index(0, 1).data().toString(), QStringLiteral("USD"));
        QVERIFY(model.setSearch(QStringLiteral("U'S")));
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(model.setSearch(QString()));
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(model.addRate());
        QVERIFY(model.setData(model.index(0, 1), QStringLiteral("jpy")));
        QString error;
        QVERIFY2(model.saveChanges(error), qPrintable(error));
        QVERIFY(model.setSearch(QStringLiteral("JPY")));
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.setData(model.index(0, 2), 0.63));
        QVERIFY2(model.saveChanges(error), qPrintable(error));
        QCOMPARE(db.latest(QStringLiteral("JPY"), QDate::currentDate()).value, 0.63);
        QVERIFY(model.removeRow(0));
        QVERIFY2(model.saveChanges(error), qPrintable(error));
        QVERIFY(!db.exists({QDate::currentDate(), QStringLiteral("JPY"), 0.63, QStringLiteral("Вручную")}));
    }

    void filtersAndNumericSorting()
    {
        Rates db;
        QVERIFY(db.open(QStringLiteral(":memory:")));
        QVERIFY(db.put({QDate::currentDate(), QStringLiteral("USD"), 90, QStringLiteral("ЦБ РФ")}));
        QVERIFY(db.put({QDate::currentDate(), QStringLiteral("EUR"), 100, QStringLiteral("Вручную")}));
        RateTableModel model(db);
        model.sort(2, Qt::DescendingOrder);
        QCOMPARE(model.index(0, 1).data().toString(), QStringLiteral("EUR"));
        model.sort(2, Qt::AscendingOrder);
        QCOMPARE(model.index(0, 1).data().toString(), QStringLiteral("USD"));
        QVERIFY(model.setSource(RateTableModel::Source::Manual));
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.setSearch(QStringLiteral("USD")));
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(model.setSource(RateTableModel::Source::Bank));
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.setData(model.index(0, 2), 91.0));
        model.sort(2, Qt::DescendingOrder);
        QVERIFY(model.isDirty());
        QVERIFY(!model.setSource(RateTableModel::Source::All));
    }

    void asynchronousImportAndReopen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto source = rate(QStringLiteral("USD"), 92);
        const QString path = dir.filePath(QStringLiteral("rates.json"));
        const QString dbPath = dir.filePath(QStringLiteral("rates.sqlite"));
        QString error;
        QVERIFY2(writeExchangeFile(path, {source}, error), qPrintable(error));
        QThread thread;
        auto *worker = new Importer(QSharedPointer<ImportState>::create());
        worker->moveToThread(&thread);
        connect(&thread, &QThread::started, worker, [worker,path,dbPath] { worker->importInto(path, dbPath); });
        connect(worker, &Importer::finished, &thread, &QThread::quit, Qt::DirectConnection);
        connect(&thread, &QThread::finished, worker, &Importer::deleteLater);
        QSignalSpy finished(&thread, &QThread::finished);
        const auto cleanup = qScopeGuard([&thread] { thread.quit(); thread.wait(); });
        thread.start();
        QTRY_COMPARE(finished.size(), 1);
        Rates db;
        QVERIFY(db.open(dbPath));
        QCOMPARE(db.list().size(), 1);
        QCOMPARE(db.list().first().source, source.source);
        QCOMPARE(db.list().first().value, source.value);
        QVERIFY(!db.save({rate(QStringLiteral("USD"), 100)}, [] { return true; }));
        QCOMPARE(db.list().first().value, source.value);
    }

    void jsonAndXmlRoundTrip()
    {
        const QList<Rate> original{rate(QStringLiteral("JPY"), 0.632512345678901)};
        QList<Rate> restored;
        QVERIFY(readJson(makeJson(original), restored, true));
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().value, original.first().value);
        const QByteArray xml = makeXml(original);
        QVERIFY(xml.contains("&amp;"));
        QVERIFY(readXml(xml, restored, true));
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().code, original.first().code);
        QCOMPARE(restored.first().source, original.first().source);
        QCOMPARE(restored.first().value, original.first().value);
        QVERIFY(!readXml(xml + "<extra/>", restored, true));
        QVERIFY(!readXml("<rates version=\"1\"><rate/></rates>", restored));
        QVERIFY(!readJson("[{}]", restored));
        QCOMPARE(restored.size(), 1);
    }

    void filesAndImporter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QList<Rate> original{rate(QStringLiteral("USD"), 90)};
        QString error;
        const QString path = dir.filePath(QStringLiteral("rates.xml"));
        QVERIFY2(writeExchangeFile(path, original, error), qPrintable(error));
        QVERIFY(!writeExchangeFile(dir.filePath(QStringLiteral("rates.txt")), original, error));
        QVERIFY(compareExchangeFormats(original).contains(QStringLiteral("XML:")));
        auto state = QSharedPointer<ImportState>::create();
        Importer importer(state);
        QSignalSpy ready(&importer, &Importer::ready);
        QSignalSpy failed(&importer, &Importer::errorOccurred);
        QVERIFY(ready.isValid());
        QVERIFY(failed.isValid());
        importer.parse(path);
        QCOMPARE(ready.size(), 1);
        QCOMPARE(failed.size(), 0);
        const auto restored = qvariant_cast<QList<Rate>>(ready.takeFirst().first());
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().source, original.first().source);
        importer.parse(dir.filePath(QStringLiteral("missing.xml")));
        QCOMPARE(failed.size(), 1);
    }
};

QTEST_GUILESS_MAIN(DataTest)
#include "tst_data.moc"
