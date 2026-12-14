#pragma once
#include "rates.h"
#include <QMutex>
#include <QObject>

class Importer : public QObject {
    Q_OBJECT
public:
    void cancel();
public slots:
    void parse(const QString &path);
signals:
    void progress(int percent);
    void errorOccurred(QString error);
    void ready(QList<Rate> rates);
    void finished();
private:
    bool cancelled();
    QMutex m_mutex;
    bool m_stop = false;
};

class QWidget;
void showFiles(QWidget *parent, const QString &path);
bool writeRates(const QString &path, const QList<Rate> &rates, QString &error);

