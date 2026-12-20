#pragma once
#include "rates.h"
#include <QMutex>
#include <QObject>
#include <QSharedPointer>

// Межпоточный флаг отмены, читаемый и меняемый под одним мьютексом.
class ImportState {
public:
    void cancel();
    bool cancelled();
private:
    QMutex m_mutex;
    bool m_stop = false;
};

// Читает/проверяет файл и записывает пакет к SQLite вне GUI-потока.
class Importer : public QObject {
    Q_OBJECT
public:
    explicit Importer(QSharedPointer<ImportState> state) : m_state(state) {}
public slots:
    void parse(const QString &path);
    void importInto(const QString &path, const QString &databasePath);
signals:
    void progress(int percent);
    void errorOccurred(QString error);
    void ready(QList<Rate> rates);
    void finished();
private:
    void run(const QString &path, const QString &databasePath);
    QSharedPointer<ImportState> m_state;
};

bool writeExchangeFile(const QString &path, const QList<Rate> &rates, QString &error);
QString compareExchangeFormats(const QList<Rate> &rates);
