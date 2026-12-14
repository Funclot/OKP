#include "window.h"
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStatusBar>
#include <QListView>
#include <QSortFilterProxyModel>
#include "items.h"
#include "effects.h"
#include "files.h"
#include <QThread>
#include <QProgressBar>
#include <QSqlQuery>
#include <QUrlQuery>
#include <QVBoxLayout>

bool Window::selected(Rate &rate) const
{
    const QModelIndex index = m_table->currentIndex();
    if (!index.isValid()) return false;
    rate = m_model->rate(m_filter->mapToSource(index));
    return true;
}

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
    code->setMaxLength(3);
    auto *value = new QDoubleSpinBox(&dialog);
    value->setDecimals(6);
    value->setRange(0.000001,10000000);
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

void Window::removeRate()
{
    Rate rate;
    if (!selected(rate)) { note(QStringLiteral("Сначала выберите строку.")); return; }
    if (QMessageBox::question(this,QStringLiteral("Удаление"),
        QStringLiteral("Удалить %1 за %2?").arg(rate.code,dateText(rate.date))) != QMessageBox::Yes) return;
    if (!m_rates.erase(rate)) { note(m_rates.error()); return; }
    updateView();
    note(QStringLiteral("Курс удалён."));
}

// Запрос не блокирует окно. При ошибке остаются записи, сохранённые в SQLite.
void Window::loadCbr()
{
    if (m_loading) { note(QStringLiteral("Загрузка уже идёт.")); return; }
    m_loading = true;
    m_spinner->setBusy(true);
    QUrl url(QStringLiteral("https://www.cbr.ru/scripts/XML_daily.asp"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("date_req"),m_date->date().toString(QStringLiteral("dd/MM/yyyy")));
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setTransferTimeout(9000);
    auto *reply = m_net->get(request);
    note(QStringLiteral("Загружаю курсы ЦБ…"));
    connect(reply,&QNetworkReply::finished,this,[this,reply] {
        m_loading = false;
        m_spinner->setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            note(QStringLiteral("ЦБ недоступен. Используется кэш: %1").arg(reply->errorString()));
        } else {
            const QList<Rate> rates = readCbr(reply->readAll());
            if (rates.isEmpty()) note(QStringLiteral("ЦБ не вернул корректных курсов. Кэш сохранён."));
            else if (!m_rates.save(rates)) note(m_rates.error());
            else {
                updateView();
                note(QStringLiteral("ЦБ: сохранено %1 курсов за %2.").arg(rates.size()).arg(dateText(rates.first().date)));
            }
        }
        reply->deleteLater();
    });
}

void Window::saveFile()
{
    const QString path = QFileDialog::getSaveFileName(this,QStringLiteral("Экспорт"),
        QStringLiteral("rates.json"),QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const QByteArray data = makeJson(m_rates.list());
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        note(QStringLiteral("Не удалось сохранить файл."));
        return;
    }
    note(QStringLiteral("JSON сохранён."));
    toast(centralWidget(), QStringLiteral("JSON сохранён"));
}

void Window::openFile()
{
    if (m_thread) return;
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Импорт"),
        QString(), QStringLiteral("JSON (*.json)"));
    if (path.isEmpty()) return;
    if (QMessageBox::question(this, QStringLiteral("Импорт"),
        QStringLiteral("Импортировать курсы? Совпадающие даты и коды будут заменены.")) != QMessageBox::Yes) return;
    m_thread = new QThread(this);
    m_import = QSharedPointer<ImportState>::create();
    auto *worker = new Importer(m_import);
    auto *thread = m_thread;
    worker->moveToThread(thread);
    m_progress->setValue(0);
    m_progress->show();
    connect(thread, &QThread::started, worker, [worker,path] { worker->parse(path); });
    connect(worker, &Importer::progress, m_progress, &QProgressBar::setValue, Qt::QueuedConnection);
    connect(worker, &Importer::errorOccurred, this, [this](const QString &error) {
        QMessageBox::warning(this, QStringLiteral("Импорт"), error);
    }, Qt::QueuedConnection);
    connect(worker, &Importer::ready, this, [this](const QList<Rate> &rates) {
        if (!m_rates.save(rates)) { note(m_rates.error()); return; }
        updateView();
        note(QStringLiteral("JSON импортирован."));
        toast(centralWidget(), QStringLiteral("JSON импортирован"));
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
    statusBar()->showMessage(message,9000);
    if (m_preview) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QFile log(dir + QStringLiteral("/actions.log"));
    if (log.open(QIODevice::Append)) {
        const QString line = QStringLiteral("%1 %2\n")
            .arg(QDateTime::currentDateTime().toString(Qt::ISODate),message);
        log.write(line.toUtf8());
    }
}

void Window::clearRates()
{
    if (QMessageBox::question(this, QStringLiteral("Очистка"), QStringLiteral("Удалить все сохранённые курсы?")) != QMessageBox::Yes)
        return;
    QSqlQuery query(m_rates.database());
    if (!query.exec(QStringLiteral("DELETE FROM rates"))) { note(QStringLiteral("Не удалось очистить список.")); return; }
    updateView();
    note(QStringLiteral("Список очищен."));
}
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