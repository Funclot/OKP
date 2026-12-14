#include "files.h"
#include <QThread>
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
            else if (!readJson(data, rates)) emit errorOccurred(QStringLiteral("Неверный формат JSON курсов."));
            else if (!m_state->cancelled()) { emit progress(100); emit ready(rates); }
        }
    }
    emit finished();
}

