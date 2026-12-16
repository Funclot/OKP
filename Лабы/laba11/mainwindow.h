#pragma once
#include <QMainWindow>
#include "database.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTableView;
class QSqlTableModel;

class MainWindow : public QMainWindow
{
public:
    MainWindow();
    ~MainWindow() override;
private:
    void log(const QString &message);
    void warn(const QString &message);
    void status();
    void groups();
    void filter();
    void add();
    void remove();
    bool save();
    void reload();
    void batch(bool rollback);
    void schemaError();

    Database database;
    QSqlTableModel *model = nullptr;
    QTableView *table = nullptr;
    QLineEdit *search = nullptr;
    QComboBox *group = nullptr;
    QLabel *summary = nullptr;
    QPlainTextEdit *journal = nullptr;
};
