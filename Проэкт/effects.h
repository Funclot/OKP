#pragma once
#include <QDialog>
#include <QObject>
#include <QWidget>
class QPropertyAnimation;
class QCloseEvent;
class QLabel;

class NumericFilter : public QObject {
public:
    using QObject::QObject;
    static void attach(QWidget *spin);
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};
