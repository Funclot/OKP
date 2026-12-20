#pragma once
#include "rates.h"
#include <QMainWindow>
#include <QSharedPointer>

class Chart;
class Spinner;
class ImportState;
class QThread;
class QTimer;
class QProgressBar;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class CurrencyApiClient;
class QSortFilterProxyModel;
class ItemModel;
class QListView;

// Главное окно: расчёт, таблица истории и график в одном месте.
class Window : public QMainWindow {
public:
    Window(Rates &rates, const QString &dir, bool preview = false);
    ~Window() override;
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void updateView();
    void convert();
    bool selected(Rate &rate) const;
    void change(bool edit);
    void removeRate();
    void clearRates();
    void loadCbr();
    void saveFile();
    void saveLocal(bool feedback = false);
    void openFile();
    void setTheme(bool dark);
    void note(const QString &message);

    Rates &m_rates;
    QString m_dir;
    Chart *m_chart;
    Spinner *m_spinner;
    QProgressBar *m_progress;
    QThread *m_thread = nullptr;
    QTimer *m_saveDelay = nullptr;
    QSharedPointer<ImportState> m_import;
    QListView *m_table;
    ItemModel *m_model;
    QSortFilterProxyModel *m_filter;
    QComboBox *m_from;
    QComboBox *m_to;
    QComboBox *m_chartCode;
    QDateEdit *m_date;
    QDoubleSpinBox *m_amount;
    QLabel *m_result;
    QLineEdit *m_find;
    CurrencyApiClient *m_api;
    bool m_loading = false;
    bool m_dark = false;
    bool m_preview = false;
};
