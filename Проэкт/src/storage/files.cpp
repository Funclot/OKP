#include "files.h"
#include <QThread>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

// Защищает флаг от одновременного изменения потоком GUI и импорта.
void ImportState::cancel()
{
    QMutexLocker lock(&m_mutex);
    m_stop = true;
}

bool ImportState::cancelled()
{
    QMutexLocker lock(&m_mutex);
    return m_stop || QThread::currentThread()->isInterruptionRequested();
}

void Importer::parse(const QString &path)
{
    run(path, {});
}

// Reuse the parser and persist to SQLite only if the caller supplied a database.
void Importer::importInto(const QString &path, const QString &databasePath)
{
    run(path, databasePath);
}

// Ограничение объёма защищает от случайного импорта произвольного большого файла.
namespace {
constexpr qint64 MAX_IMPORT_BYTES = 32 * 1024 * 1024;
constexpr qint64 IMPORT_BLOCK_BYTES = 64 * 1024;
constexpr int READ_PROGRESS_MAX = 95;
constexpr int IMPORT_COMPLETE = 100;
constexpr int NANOSECONDS_PER_MICROSECOND = 1000;
}

// На потоке импорта отдельное SQLite-соединение; оригинальная модель обновится после commit.
void Importer::run(const QString &path, const QString &databasePath)
{
    QFile file(path);
    if (!QFileInfo(path).isFile()) emit errorOccurred(QStringLiteral("Файл не найден."));
    else if (!file.open(QIODevice::ReadOnly)) emit errorOccurred(file.errorString());
    else if (file.size() > MAX_IMPORT_BYTES) emit errorOccurred(QStringLiteral("Файл больше 32 МиБ."));
    else {
        QByteArray data;
        int previous = -1;
        const qint64 size = qMax<qint64>(1, file.size());
        while (!file.atEnd() && !m_state->cancelled()) {
            data += file.read(IMPORT_BLOCK_BYTES);
            if (file.error() != QFile::NoError) break;
            const int percent = int(file.pos() * READ_PROGRESS_MAX / size);
            if (percent != previous) { emit progress(percent); previous = percent; }
        }
        if (!m_state->cancelled()) {
            QList<Rate> rates;
            if (file.error() != QFile::NoError) emit errorOccurred(file.errorString());
            else {
                const bool xml = QFileInfo(path).suffix().compare(QStringLiteral("xml"), Qt::CaseInsensitive) == 0;
                const bool json = QFileInfo(path).suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0;
                if (!(xml ? readXml(data, rates, true) : json && readJson(data, rates, true)))
                    emit errorOccurred(QStringLiteral("Неверный формат или повреждённый файл JSON/XML."));
                else if (!m_state->cancelled()) {
                    if (databasePath.isEmpty()) {
                        emit progress(IMPORT_COMPLETE);
                        emit ready(rates);
                    } else {
                        Rates db;
                        if (!db.open(databasePath) || !db.save(rates, [this] { return m_state->cancelled(); })) {
                            if (!m_state->cancelled()) emit errorOccurred(db.error());
                        } else if (!m_state->cancelled()) {
                            emit progress(IMPORT_COMPLETE);
                            emit ready(rates);
                        }
                    }
                }
            }
        }
    }
    emit finished();
}

// Serialize based on the extension and replace the destination atomically.
bool writeExchangeFile(const QString &path, const QList<Rate> &rates, QString &error)
{
    error.clear();
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QStringLiteral("json") && suffix != QStringLiteral("xml")) {
        error = QStringLiteral("Выберите формат JSON или XML.");
        return false;
    }
    const QByteArray data = suffix == QStringLiteral("xml") ? makeXml(rates) : makeJson(rates);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

// Benchmark one pass for each format and report actual serialized byte sizes.
QString compareExchangeFormats(const QList<Rate> &rates)
{
    QElapsedTimer timer;
    timer.start();
    const QByteArray json = makeJson(rates);
    const qint64 jsonWrite = timer.nsecsElapsed();
    timer.restart();
    const QByteArray xml = makeXml(rates);
    const qint64 xmlWrite = timer.nsecsElapsed();
    QList<Rate> restored;
    timer.restart();
    if (!readJson(json, restored, true) || restored.size() != rates.size())
        return QStringLiteral("Ошибка контрольного чтения JSON.");
    const qint64 jsonRead = timer.nsecsElapsed();
    timer.restart();
    if (!readXml(xml, restored, true) || restored.size() != rates.size())
        return QStringLiteral("Ошибка контрольного чтения XML.");
    const qint64 xmlRead = timer.nsecsElapsed();
    return QStringLiteral("Записей: %1\nJSON: %2 байт, запись %3 мкс, чтение %4 мкс."
                          "\nXML: %5 байт, запись %6 мкс, чтение %7 мкс."
                          "\n\nJSON: документ из массива объектов (QJsonDocument)."
                          "\nXML: поток элементов и атрибутов (QXmlStreamReader)."
                          "\nВремя зависит от объёма данных и компьютера.")
        .arg(rates.size()).arg(json.size()).arg(jsonWrite / NANOSECONDS_PER_MICROSECOND).arg(jsonRead / NANOSECONDS_PER_MICROSECOND)
        .arg(xml.size()).arg(xmlWrite / NANOSECONDS_PER_MICROSECOND).arg(xmlRead / NANOSECONDS_PER_MICROSECOND);
}
