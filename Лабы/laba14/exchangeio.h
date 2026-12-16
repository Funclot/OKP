#pragma once
#include <QtCore>

enum class Format { Json, Xml, Csv };
struct Record {
    QString at, from, to;
    double amount, rate, result;
    QString key() const;
};
struct Metrics {
    qint64 bytes = 0, micros = 0;
    int skipped = 0;
};
QString extension(Format f);
bool writeJournal(Format f, const QString &path, const QList<Record> &rows, Metrics &m, QString &error);
bool readJournal(Format f, const QString &path, QList<Record> &rows, Metrics &m, QString &error);
