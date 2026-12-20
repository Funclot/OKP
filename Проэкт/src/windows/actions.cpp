#include "window.h"
#include "currencyapi.h"
#include <QDebug>
#include <QRegularExpressionValidator>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QStatusBar>
#include <QListView>
#include <QSortFilterProxyModel>
#include "items.h"
#include "effects.h"
#include "files.h"
#include "filemanager.h"
#include <QThread>
#include <QProgressBar>
#include <QVBoxLayout>

namespace {
constexpr int CURRENCY_CODE_LENGTH = 3;
constexpr int RATE_INPUT_DECIMALS = 6;
constexpr double MIN_RATE_INPUT = 0.000001;
constexpr double MAX_RATE_INPUT = 10000000;
constexpr int STATUS_DURATION_MS = 9000;
}

// Map the filtered view index back to the data model before editing or deleting.
bool Window::selected(Rate &rate) const
{
    const QModelIndex index = m_table->currentIndex();
    if (!index.isValid()) return false;
    Q_ASSERT(index.model() == m_filter);
    const auto source = m_filter->mapToSource(index);
    if (!source.isValid()) return false;
    rate = m_model->rate(source);
    return valid(rate);
}

// Проверяет код, границы курса и уникальность пары дата/валюта перед записью.
void Window::change(bool edit)
{
    Rate old;
    if (edit && !selected(old)) { note(QStringLiteral("Сначала выберите строку.")); return; }
    FadeDialog dialog(this);
    dialog.setWindowTitle(edit ? QStringLiteral("Изменить курс") : QStringLiteral("Добавить курс"));
    auto *layout = new QFormLayout(&dialog);
    auto *date = new QDateEdit(edit ? old.date : m_date->date(),&dialog);
    date->setCalendarPopup(true);
    date->setMaximumDate(QDate::currentDate());
    date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    auto *code = new QLineEdit(edit ? old.code : QStringLiteral("USD"),&dialog);
    code->setMaxLength(CURRENCY_CODE_LENGTH);
    code->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[A-Za-z]{3}")),code));
    auto *value = new QDoubleSpinBox(&dialog);
    value->setDecimals(RATE_INPUT_DECIMALS);
    value->setRange(MIN_RATE_INPUT,MAX_RATE_INPUT);
    value->setValue(edit ? old.value : 1);
    NumericFilter::attach(value);
    layout->addRow(QStringLiteral("Дата:"),date);
    layout->addRow(QStringLiteral("Код:"),code);
    layout->addRow(QStringLiteral("Руб. за 1 ед.:"),value);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
    layout->addRow(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&] {
        const Rate rate{date->date(), code->text().trimmed().toUpper(), value->value(),
                        QStringLiteral("Вручную")};
        if (!valid(rate)) {
            QMessageBox::warning(&dialog,QStringLiteral("Курс"),QStringLiteral("Введите три буквы латиницей, например USD. RUB — базовая валюта."));
            return;
        }
        const bool same = edit && old.date == rate.date && old.code == rate.code;
        if (!same && m_rates.exists(rate)) {
            QMessageBox::warning(&dialog,QStringLiteral("Курс"),QStringLiteral("Запись с таким кодом и датой уже есть."));
            return;
        }
        if (!(edit ? m_rates.edit(old,rate) : m_rates.put(rate))) {
            QMessageBox::warning(&dialog,QStringLiteral("SQLite"),m_rates.error());
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() == QDialog::Accepted) {
        updateView();
        note(edit ? QStringLiteral("Курс изменён.") : QStringLiteral("Курс добавлен."));
    }
}

// Confirm deletion before changing SQLite, then refresh visible data.
void Window::removeRate()
{
    Rate rate;
    if (!selected(rate)) { note(QStringLiteral("Сначала выберите строку.")); return; }
    if (QMessageBox::question(this,QStringLiteral("Удаление"),
        QStringLiteral("Удалить %1 за %2?").arg(rate.code,dateText(rate.date))) != QMessageBox::Yes) return;
    if (!m_rates.erase(rate)) { qWarning().noquote() << m_rates.error(); QMessageBox::warning(this,QStringLiteral("SQLite"),m_rates.error()); return; }
    updateView();
    note(QStringLiteral("Курс удалён."));
}

// Запрос не блокирует окно. При ошибке остаются записи, сохранённые в SQLite.
void Window::loadCbr()
{
    if (m_loading) { note(QStringLiteral("Загрузка уже идёт.")); return; }
    m_loading = true;
    m_spinner->setBusy(true);
    note(QStringLiteral("Загружаю курсы ЦБ…"));
    m_api->fetch(m_date->date());
}

// Choose a format from the dialog and export the current SQLite snapshot.
void Window::saveFile()
{
    QDir dir(m_dir);
    QString selectedFormat;
    QString path = QFileDialog::getSaveFileName(this,QStringLiteral("Экспорт"),
        dir.filePath(QStringLiteral("rates")),QStringLiteral("JSON (*.json);;XML (*.xml)"), &selectedFormat);
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty())
        path += selectedFormat.startsWith(QStringLiteral("XML")) ? QStringLiteral(".xml") : QStringLiteral(".json");
    QString error;
    if (!writeExchangeFile(path, m_rates.list(), error)) {
        qWarning().noquote() << error;
        QMessageBox::warning(this,QStringLiteral("Экспорт"),error);
        return;
    }
    note(QStringLiteral("Файл курсов сохранён: %1").arg(QFileInfo(path).fileName()));
    toast(centralWidget(), QStringLiteral("Экспорт выполнен"));
}

// Передаёт чтение и SQL-транзакцию потоку импорта; GUI получает только результат.
void Window::openFile()
{
    if (m_thread) return;
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Импорт"),
        m_dir, QStringLiteral("JSON и XML (*.json *.xml);;JSON (*.json);;XML (*.xml)"));
    if (path.isEmpty()) return;
    if (QMessageBox::question(this, QStringLiteral("Импорт"),
        QStringLiteral("Импортировать курсы? Совпадающие даты и коды будут заменены.")) != QMessageBox::Yes) return;
    m_thread = new QThread(this);
    m_import = QSharedPointer<ImportState>::create();
    auto *worker = new Importer(m_import);
    auto *thread = m_thread;
    const QString databasePath = QDir(m_dir).filePath(QStringLiteral("rates.sqlite"));
    worker->moveToThread(thread);
    m_progress->setValue(0);
    m_progress->show();
    connect(thread, &QThread::started, worker, [worker,path,databasePath] { worker->importInto(path, databasePath); });
    connect(worker, &Importer::progress, m_progress, &QProgressBar::setValue, Qt::QueuedConnection);
    connect(worker, &Importer::errorOccurred, this, [this](const QString &error) {
        qWarning().noquote() << error;
        QMessageBox::warning(this, QStringLiteral("Импорт"), error);
    }, Qt::QueuedConnection);
    connect(worker, &Importer::ready, this, [this](const QList<Rate> &) {
        updateView();
        note(QStringLiteral("Курсы импортированы."));
        toast(centralWidget(), QStringLiteral("Импорт выполнен"));
    }, Qt::QueuedConnection);
    connect(worker, &Importer::finished, thread, &QThread::quit, Qt::DirectConnection);
    connect(thread, &QThread::finished, worker, &Importer::deleteLater);
    connect(thread, &QThread::finished, this, [this,thread] {
        m_import.clear();
        m_thread = nullptr;
        m_progress->hide();
        thread->deleteLater();
    });
    thread->start();
}

void Window::note(const QString &message)
{
    statusBar()->showMessage(message,STATUS_DURATION_MS);
    qInfo().noquote() << message;
}

// Подтверждение обязательно: пользователь должен явно согласиться на очистку.
void Window::clearRates()
{
    if (QMessageBox::question(this, QStringLiteral("Очистка"), QStringLiteral("Удалить все сохранённые курсы?")) != QMessageBox::Yes)
        return;
    if (!m_rates.clear()) { const auto error=m_rates.error(); qWarning().noquote() << error; QMessageBox::warning(this,QStringLiteral("SQLite"),error); return; }
    updateView();
    note(QStringLiteral("Список очищен."));
}
// Write the recovery snapshot without reopening or replacing the SQLite database.
void Window::saveLocal(bool feedback)
{
    QString error;
    if (!writeRates(m_dir + QStringLiteral("/rates.json"), m_rates.list(), error)) {
        if(feedback) QMessageBox::warning(this, QStringLiteral("Сохранение"), error);
        else note(error);
    } else if (feedback) {
        note(QStringLiteral("Данные сохранены."));
        toast(centralWidget(), QStringLiteral("Данные сохранены"));
    }
}
