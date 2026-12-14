#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QStringList>
#include <QThread>
#include <algorithm>

class FileParser : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    void reset()
    {
        QMutexLocker lock(&mutex);
        stopped = false;
        counts.clear();
    }

    void cancel()
    {
        QMutexLocker lock(&mutex);
        stopped = true;
    }

    QString top(int limit) const
    {
        QHash<QString, int> copy;
        {
            QMutexLocker lock(&mutex);
            copy = counts;
        }
        auto words = copy.keys();
        std::sort(words.begin(), words.end(), [&copy](const QString &a, const QString &b) {
            return copy.value(a) == copy.value(b) ? a < b : copy.value(a) > copy.value(b);
        });
        QStringList lines;
        for (int i = 0; i < qMin(limit, int(words.size())); ++i)
            lines << QStringLiteral("%1: %2").arg(words[i]).arg(copy.value(words[i]));
        return lines.join('\n');
    }

public slots:
    void parse(const QString &path)
    {
        qInfo() << "[WORKER] parse" << QThread::currentThread();
        QFileInfo info(path);
        if (!info.exists()) { emit errorOccurred("Файл не найден."); return; }
        if (!info.isFile()) { emit errorOccurred("Путь не является файлом."); return; }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) { emit errorOccurred(file.errorString()); return; }
        const qint64 size = file.size();
        if (!size) { emit errorOccurred("Файл пуст."); return; }

        QElapsedTimer timer;
        timer.start();
        QRegularExpression pattern(QStringLiteral("[\\p{L}\\p{N}]+"));
        QHash<QString, int> batch;
        qint64 bytes = 0;
        int total = 0, last = -1, lines = 0;
        emit progress(0);
        auto flush = [&] {
            QMutexLocker lock(&mutex);
            for (auto it = batch.cbegin(); it != batch.cend(); ++it)
                counts[it.key()] += it.value();
            batch.clear();
            return stopped;
        };
        while (!file.atEnd()) {
            QByteArray line = file.readLine();
            if (file.error() != QFile::NoError) { emit errorOccurred(file.errorString()); return; }
            QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
            const QString text = decoder(line);
            if (decoder.hasError() || text.contains(QChar(u'\0'))) {
                emit errorOccurred("Нужен текстовый файл в UTF-8.");
                return;
            }
            bytes += line.size();
            auto words = pattern.globalMatch(text);
            while (words.hasNext()) {
                ++batch[words.next().captured().toLower()];
                ++total;
            }
            if (++lines % 256 == 0) {
                if (flush()) { emit cancelled(); return; }
                int percent = int(100 * bytes / size);
                if (percent != last) { last = percent; emit progress(percent); }
            }
        }
        if (flush()) { emit cancelled(); return; }
        int unique;
        { QMutexLocker lock(&mutex); unique = counts.size(); }
        emit done(total, unique, timer.elapsed());
    }

signals:
    void progress(int value);
    void done(int total, int unique, qint64 ms);
    void errorOccurred(const QString &message);
    void cancelled();

private:
    mutable QMutex mutex;
    QHash<QString, int> counts;
    bool stopped = false;
};
