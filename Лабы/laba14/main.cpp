#include <QtWidgets>
#include "exchangeio.h"
#include "ratesclient.h"

class Window : public QWidget {
    QNetworkAccessManager network{this};
    Rates rates;
    QList<Record> journal;
    QComboBox *from = new QComboBox, *to = new QComboBox;
    QDoubleSpinBox *amount = new QDoubleSpinBox;
    QLabel *info = new QLabel, *result = new QLabel, *status = new QLabel;
    QTableWidget *history = new QTableWidget, *comparison = new QTableWidget;
    QPushButton *refresh = nullptr, *convert = nullptr;
    QString source;

    void message(const QString &text) { status->setText(text); qInfo().noquote()<<text; }
    void use(const Rates &r, const QString &label) {
        rates=r; source=label;
        auto fill=[&](QComboBox *box,const QString &preferred){
            const auto code=box->currentText().isEmpty()?preferred:box->currentText();
            box->clear(); box->addItems(r.values.keys());
            if (box->findText(code)>=0) box->setCurrentText(code);
        };
        fill(from,"USD"); fill(to,"RUB"); convert->setEnabled(true); updateInfo();
    }
    void updateInfo() {
        if (rates.values.isEmpty()) { info->setText("Курсы не загружены"); return; }
        info->setText(QString("Источник: %1 | База: %2 | Валют: %3 | Возраст: %4 с%5\n"
                              "Обновление сервиса: %6 | Получены: %7")
            .arg(source,rates.base).arg(rates.values.size()).arg(rates.age())
            .arg(source!="демо" && !rates.fresh() ? " (курсы устарели)" : "")
            .arg(rates.updated.toLocalTime().toString("dd.MM.yyyy HH:mm"),
                 rates.fetched.toLocalTime().toString("dd.MM.yyyy HH:mm")));
    }
    void fetch() {
        refresh->setEnabled(false); message("Запрос курсов отправлен…");
        requestRates(network,this,[this](Rates data,QString error) {
            refresh->setEnabled(true);
            if (error.isEmpty()) { use(data,"сеть"); message("Курсы получены"); return; }
            Rates cached; QString cacheError;
            if (cachedRates(cached,cacheError)) {
                use(cached,cached.fresh() ? "кэш" : "устаревший кэш");
                message(error+". Использован сохранённый кэш.");
            } else message(error+". Кэш недоступен: "+cacheError);
        });
    }
    static void headers(QTableWidget *t,const QStringList &names) {
        t->setColumnCount(names.size());
        t->setHorizontalHeaderLabels(names);
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    }
    static void row(QTableWidget *t,int i,const QStringList &values) {
        for (int j=0;j<values.size();++j) t->setItem(i,j,new QTableWidgetItem(values[j]));
    }
    void showJournal() {
        history->setRowCount(journal.size());
        for (int i=0;i<journal.size();++i) {
            const auto &r=journal[i];
            row(history,i,{QDateTime::fromString(r.at,Qt::ISODateWithMs).toLocalTime().toString("dd.MM.yyyy HH:mm:ss"),
                           r.from,r.to,QString::number(r.amount,'f',2),QString::number(r.rate,'g',8),
                           QString::number(r.result,'f',2)});
        }
        history->scrollToBottom();
    }
    void save() {
        Metrics m; QString error;
        if (!writeJournal(Format::Json,dataPath("journal.json"),journal,m,error))
            message("Не удалось сохранить журнал: "+error);
    }
    void calculate() {
        const double rate=rates.values.value(to->currentText())/rates.values.value(from->currentText());
        const Record r{QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs),from->currentText(),
                       to->currentText(),amount->value(),rate,amount->value()*rate};
        result->setText(QString("%1 %2 = %3 %4").arg(QLocale().toString(r.amount,'f',2),r.from,
                                                   QLocale().toString(r.result,'f',2),r.to));
        journal.append(r); showJournal(); save();
    }
    void exchange(Format f,bool importing) {
        const QString ext=extension(f), name=ext.toUpper(), mask=QString("%1 (*.%2)").arg(name,ext);
        if (!importing && journal.isEmpty()) { message("Журнал пуст"); return; }
        const QString path=importing ? QFileDialog::getOpenFileName(this,"Импорт "+name,{},mask)
            : QFileDialog::getSaveFileName(this,"Экспорт "+name,"conversions."+ext,mask);
        if (path.isEmpty()) return;
        Metrics m; QString error;
        QList<Record> loaded;
        const bool ok=importing ? readJournal(f,path,loaded,m,error) : writeJournal(f,path,journal,m,error);
        if (!ok) { message(path+": "+error); QMessageBox::warning(this,"Ошибка файла",status->text()); return; }
        int added=0;
        if (importing) {
            QSet<QString> keys;
            for (const auto &r : std::as_const(journal)) keys.insert(r.key());
            for (const auto &r : std::as_const(loaded))
                if (!keys.contains(r.key())) { keys.insert(r.key()); journal.append(r); ++added; }
            showJournal(); save();
        }
        message(QString("%1: %2 байт, %3 мкс. ").arg(name).arg(m.bytes).arg(m.micros)+
                (importing ? QString("Добавлено: %1, повреждено: %2, повторов: %3").arg(added).arg(m.skipped).arg(loaded.size()-added)
                           : QString("Записей: %1").arg(journal.size())));
    }
    void compare() {
        if (journal.isEmpty()) { message("Для сравнения выполните конвертацию"); return; }
        QTemporaryDir tmp;
        if (!tmp.isValid()) { message("Не удалось создать временный каталог"); return; }
        comparison->setRowCount(3);
        comparison->clearContents();
        for (int i=0;i<3;++i) {
            const auto f=static_cast<Format>(i);
            const auto path=tmp.filePath("journal."+extension(f));
            Metrics w,r; QString error; QList<Record> restored;
            if (!writeJournal(f,path,journal,w,error) || !readJournal(f,path,restored,r,error)) {
                row(comparison,i,{extension(f).toUpper(),error}); continue;
            }
            bool equal=restored.size()==journal.size();
            for (int j=0;j<restored.size() && equal;++j) equal=restored[j].key()==journal[j].key();
            row(comparison,i,{extension(f).toUpper(),QString::number(w.bytes),QString::number(w.micros),
                              QString::number(r.micros),QString::number(restored.size()),equal ? "Да" : "Нет"});
        }
        message("Сравнены размер, время записи и чтения и обратимость");
    }
public:
    Window() {
        setWindowTitle("Конвертер валют — ЛР №14");
        resize(900,660);
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;
        layout->addLayout(top);
        auto button=[this](QLayout *where,const QString &name,auto fn) {
            auto *b=new QPushButton(name); where->addWidget(b);
            connect(b,&QPushButton::clicked,this,fn);
            return b;
        };
        refresh=button(top,"Обновить курсы",[this]{fetch();});
        button(top,"Показать кэш",[this]{
            Rates cached; QString error;
            if (cachedRates(cached,error)) use(cached,cached.fresh()?"кэш":"устаревший кэш");
            else message("Кэш: "+error);
        });
        button(top,"Демо-курсы",[this]{use(demoRates(),"демо"); message("Загружены демонстрационные курсы");});
        info->setWordWrap(true);
        layout->addWidget(info);
        auto *controls=new QHBoxLayout; layout->addLayout(controls);
        amount->setRange(0,1000000000); amount->setDecimals(2); amount->setValue(100);
        controls->addWidget(new QLabel("Сумма")); controls->addWidget(amount);
        controls->addWidget(from); controls->addWidget(new QLabel("→")); controls->addWidget(to);
        convert=button(controls,"Конвертировать",[this]{calculate();}); convert->setEnabled(false);
        layout->addWidget(result);
        headers(history,{"Дата","Из","В","Сумма","Курс","Результат"});
        layout->addWidget(history,3);
        auto *actions=new QHBoxLayout; layout->addLayout(actions);
        for (auto f : {Format::Json,Format::Xml,Format::Csv}) {
            button(actions,"Экспорт "+extension(f).toUpper(),[this,f]{exchange(f,false);});
            button(actions,"Импорт "+extension(f).toUpper(),[this,f]{exchange(f,true);});
        }
        auto *comparisonActions=new QHBoxLayout; layout->addLayout(comparisonActions);
        button(comparisonActions,"Сравнить форматы",[this]{compare();});
        button(comparisonActions,"Очистить журнал",[this]{
            if (QMessageBox::question(this,"Журнал","Очистить все записи?")==QMessageBox::Yes) {
                journal.clear(); showJournal(); save();
            }
        });
        headers(comparison,{"Формат","Байты","Запись, мкс","Чтение, мкс","Записей","Обратимость"});
        layout->addWidget(comparison,2);
        status->setWordWrap(true); layout->addWidget(status);
        Metrics m; QString error;
        const auto path=dataPath("journal.json");
        if (QFileInfo::exists(path) && !readJournal(Format::Json,path,journal,m,error))
            message("Не удалось открыть журнал: "+error);
        showJournal();
        QTimer *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{updateInfo();}); timer->start(1000);
        QTimer::singleShot(0,this,[this]{
            Rates cached; QString error;
            if (cachedRates(cached,error) && cached.fresh()) use(cached,"кэш");
            else fetch();
        });
    }
};

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setOrganizationName("University");
    app.setApplicationName("OKPCurrency14");
    Window w; w.show();
    return app.exec();
}
