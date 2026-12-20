#pragma once
#include "rates.h"

class QWidget;

// Записывает резервную JSON-копию атомарно и показывает папку данных.
bool writeRates(const QString &path, const QList<Rate> &rates, QString &error);
void showFiles(QWidget *parent, const QString &path);
