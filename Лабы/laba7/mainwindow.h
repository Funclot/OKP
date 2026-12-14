#pragma once
#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QLabel;

class MainWindow : public QWidget
{
public:
    explicit MainWindow(QWidget *parent = nullptr);
protected:
    bool event(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
private:
    void log(const QString &message);
    bool saveSession();
    void newSession();
    void findText();

    QLineEdit *number;
    QLineEdit *plain;
    QPlainTextEdit *journal;
    QLabel *status;
    int blockedCount = 0;
    bool finding = false;
};
