#pragma once
#include "rates.h"
#include <QMutex>
#include <QObject>
#include <QSharedPointer>

class ImportState {
public:
    void cancel();
    bool cancelled();
private:
    QMutex m_mutex;
    bool m_stop = false;
};

class Importer : public QObject {
    Q_OBJECT
public:
    explicit Importer(QSharedPointer<ImportState> state) : m_state(state) {}
public slots:
    void parse(const QString &path);
signals:
    void progress(int percent);
    void errorOccurred(QString error);
    void ready(QList<Rate> rates);
    void finished();
private:
    QSharedPointer<ImportState> m_state;
};

class QWidget;
void showFiles(QWidget *parent, const QString &path);
bool writeRates(const QString &path, const QList<Rate> &rates, QString &error);
bool writeExchangeFile(const QString &path, const QList<Rate> &rates, QString &error);
QString compareExchangeFormats(const QList<Rate> &rates);
