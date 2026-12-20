#include "files.h"
#include <QThread>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDateTime>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QItemSelectionModel>
#include <QMenu>
#include <QMessageBox>
#include <QSaveFile>
#include <QTreeView>
#include <QVBoxLayout>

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
    QFile file(path);
    if (!QFileInfo(path).isFile()) emit errorOccurred(QStringLiteral("Файл не найден."));
    else if (!file.open(QIODevice::ReadOnly)) emit errorOccurred(file.errorString());
    else {
        QByteArray data;
        int previous = -1;
        const qint64 size = qMax<qint64>(1, file.size());
        while (!file.atEnd() && !m_state->cancelled()) {
            data += file.read(65536);
            if (file.error() != QFile::NoError) break;
            const int percent = int(file.pos() * 95 / size);
            if (percent != previous) { emit progress(percent); previous = percent; }
        }
        if (!m_state->cancelled()) {
            QList<Rate> rates;
            if (file.error() != QFile::NoError) emit errorOccurred(file.errorString());
            else {
                const bool xml = QFileInfo(path).suffix().compare(QStringLiteral("xml"), Qt::CaseInsensitive) == 0;
                const bool json = QFileInfo(path).suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0;
                if (!(xml ? readXml(data, rates) : json && readJson(data, rates)))
                    emit errorOccurred(QStringLiteral("Неверный формат или повреждённый файл JSON/XML."));
                else if (!m_state->cancelled()) { emit progress(100); emit ready(rates); }
            }
        }
    }
    emit finished();
}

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
        .arg(rates.size()).arg(json.size()).arg(jsonWrite / 1000).arg(jsonRead / 1000)
        .arg(xml.size()).arg(xmlWrite / 1000).arg(xmlRead / 1000);
}
