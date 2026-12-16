#include <QtWidgets>
#include "weatherclient.h"

class Window : public QWidget {
    WeatherClient client;
    QLineEdit *city=new QLineEdit;
    QLabel *heading=new QLabel("Данные не загружены");
    QLabel *details=new QLabel;
    QLabel *status=new QLabel;
    QPlainTextEdit *journal=new QPlainTextEdit;
    QTableWidget *table=new QTableWidget(0,5);
    QJsonArray history;
    QString diaryFile=WeatherClient::dataDir()+"/diary.json";

    void log(const QString &message)
    {
        journal->appendPlainText(QTime::currentTime().toString("HH:mm:ss")+" "+message);
        qInfo().noquote()<<message;
    }
    void saveHistory()
    {
        if (!writeJson(diaryFile,{{"formatVersion",1},{"entries",history}})) log("Не удалось сохранить дневник");
    }
    void fillTable()
    {
        table->setRowCount(history.size());
        for (int i=0;i<history.size();++i) {
            const auto o=history.at(i).toObject();
            const QStringList values{QDateTime::fromString(o.value("recorded").toString(),Qt::ISODate)
                    .toLocalTime().toString("dd.MM.yyyy HH:mm"),o.value("name").toString(),
                    QString::number(o.value("temperature_2m").toDouble(),'f',1),
                    QString::number(o.value("relative_humidity_2m").toInt()),
                    weatherDescription(o.value("weather_code").toInt())};
            for (int j=0;j<values.size();++j) table->setItem(i,j,new QTableWidgetItem(values.at(j)));
        }
        table->scrollToBottom();
    }
    void display(const QJsonObject &o,const QString &source)
    {
        auto n=[&](const char *k){ return QLocale().toString(o.value(k).toDouble(),'f',1); };
        auto s=[&](const char *k){ return o.value(k).toString(); };
        auto received=QDateTime::fromString(s("received"),Qt::ISODate);
        auto age=qMax<qint64>(0,received.secsTo(QDateTime::currentDateTimeUtc()));
        heading->setText(s("name")+" — "+n("temperature_2m")+" °C");
        details->setText(QString("%1, %2 · %3, %4\n%5 · ощущается %6 °C · влажность %7%\nДавление %8 гПа · ветер %9 м/с\nНаблюдение: %10, %11")
                .arg(s("country"),s("admin1"),QString::number(o.value("latitude").toDouble(),'f',4),
                     QString::number(o.value("longitude").toDouble(),'f',4),weatherDescription(o.value("weather_code").toInt()),
                     n("apparent_temperature"),n("relative_humidity_2m"),n("pressure_msl"),n("wind_speed_10m"),
                     s("time"),s("timezone")));
        status->setText("Источник: "+source+" · получено "+received.toLocalTime().toString("dd.MM.yyyy HH:mm")
                        +QString(" (%1 с назад)").arg(age));
    }
public:
    Window()
    {
        setWindowTitle("Погодный дневник");
        resize(820,680);
        auto *layout=new QVBoxLayout(this);
        auto *row=new QHBoxLayout;
        auto *fetch=new QPushButton("Получить погоду");
        auto *cache=new QPushButton("Показать из кэша");
        auto *demo=new QPushButton("Демо-ответ");
        auto *clear=new QPushButton("Очистить дневник");
        row->addWidget(new QLabel("Город:")); row->addWidget(city,1);
        for (auto *b : {fetch,cache,demo}) row->addWidget(b);
        layout->addLayout(row);
        heading->setStyleSheet("font-size:20px;font-weight:bold");
        for (auto *l : {heading,details,status}) {l->setTextFormat(Qt::PlainText); l->setWordWrap(true);}
        layout->addWidget(heading); layout->addWidget(details);
        layout->addWidget(new QLabel("Дневник наблюдений"));
        table->setHorizontalHeaderLabels({"Записано","Город","Температура","Влажность","Описание"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        layout->addWidget(table,1);
        layout->addWidget(clear,0,Qt::AlignLeft);
        layout->addWidget(status);
        auto *credit=new QLabel("Данные: <a href=\"https://open-meteo.com/\">Open-Meteo</a> (CC BY 4.0)");
        credit->setOpenExternalLinks(true);
        layout->addWidget(credit);
        journal->setReadOnly(true); journal->setMaximumHeight(130);
        layout->addWidget(journal);
        city->setText(QSettings().value("lastCity","Москва").toString());
        for (const auto &v : readJson(diaryFile).object().value("entries").toArray())
            if (validWeather(v.toObject())) history.append(v);
        while (history.size()>100) history.removeFirst();
        fillTable();
        connect(&client,&WeatherClient::log,this,[this](const QString &line){ log(line); });
        auto start=[this](){
            auto name=city->text().trimmed();
            if (name.isEmpty()) { status->setText("Укажите город"); return; }
            QSettings().setValue("lastCity",name);
            status->setText("Выполняется запрос…"); client.fetch(name);
        };
        connect(fetch,&QPushButton::clicked,this,start);
        connect(city,&QLineEdit::returnPressed,this,start);
        connect(cache,&QPushButton::clicked,this,[this](){
            auto o=WeatherClient::cached(city->text());
            if (o.isEmpty()) status->setText("В кэше нет данных для этого города");
            else display(o,"кэш");
        });
        connect(demo,&QPushButton::clicked,&client,&WeatherClient::demo);
        connect(&client,&WeatherClient::failed,this,[this](const QString &m){
            log(m);
            if (m!="Город не найден") {
                auto o=WeatherClient::cached(city->text());
                if (!o.isEmpty()) { display(o,"кэш после ошибки"); status->setText(m+". "+status->text()); return; }
            }
            status->setText(m);
        });
        connect(&client,&WeatherClient::weather,this,[this](QJsonObject o,const QString &source){
            display(o,source);
            o.insert("recorded",QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            history.append(o); if(history.size()>100) history.removeFirst();
            fillTable(); saveHistory();
        });
        connect(clear,&QPushButton::clicked,this,[this](){
            if(QMessageBox::question(this,"Дневник","Удалить все записи?")==QMessageBox::Yes) {
                history=QJsonArray{}; fillTable(); saveHistory();
            }
        });
        log("Каталог данных: "+WeatherClient::dataDir());
    }
};

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setOrganizationName("OKP");
    app.setApplicationName("WeatherDiary");
    Window w;
    w.show();
    return app.exec();
}
