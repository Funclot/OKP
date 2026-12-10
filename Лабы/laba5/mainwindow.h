#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QListView;
class QPushButton;
class QStringListModel;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void addItem();
    void removeSelected();
    void clearAll();
    void updateStatus();

private:
    QStringListModel *model;
    QListView *view;
    QLineEdit *input;
    QLabel *status;
    QPushButton *removeButton;
};
