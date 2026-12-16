#include <QApplication>
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QDoubleValidator>
#include <QFileDialog>
#include <QFormLayout>
#include <QIntValidator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVBoxLayout>
#include "logger.h"
#include "validation.h"

class Window : public QWidget {
    QLineEdit *field[6];
    QListWidget *list;
    QLabel *status, *summary;
    QJsonArray rows;
    QLocale locale = QLocale::c();
    const QStringList keys{"name","email","phone","age","amount","code"};
    const QStringList names{"Имя","Почта","Телефон","Возраст","Сумма","Код"};
public:
    Window()
    {
        setWindowTitle("Валидация и журнал");
        resize(880, 560);
        auto root = new QVBoxLayout(this);
        auto form = new QFormLayout;
        root->addLayout(form);
        locale.setNumberOptions(QLocale::RejectGroupSeparator | QLocale::OmitGroupSeparator);
        for (int i = 0; i < 6; ++i) {
            field[i] = new QLineEdit(this);
            field[i]->setObjectName(keys[i]);
            form->addRow(names[i], field[i]);
            connect(field[i], &QLineEdit::inputRejected, this, [this,i] {
                qWarning() << "Отклонён ввод:" << names[i];
                status->setText("Отклонён ввод: " + names[i]);
            });
        }
        regex(0, R"(^[\p{L}][\p{L} -]{1,49}$)");
        regex(1, R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
        regex(2, R"(^\+[0-9]{10,15}$)");
        auto age = new QIntValidator(1, 120, field[3]);
        age->setLocale(locale);
        field[3]->setValidator(age);
        auto amount = new QDoubleValidator(0, 1000000, 2, field[4]);
        amount->setLocale(locale);
        amount->setNotation(QDoubleValidator::StandardNotation);
        field[4]->setValidator(amount);
        field[5]->setValidator(new CodeValidator(field[5]));
        field[2]->setPlaceholderText("+79001234567");
        field[4]->setPlaceholderText("1234.56");
        field[5]->setPlaceholderText("AB-1234");

        auto buttons = new QHBoxLayout;
        root->addLayout(buttons);
        auto button = [this,buttons](const QString &title, auto action) {
            auto b = new QPushButton(title, this);
            buttons->addWidget(b);
            connect(b, &QPushButton::clicked, this, action);
        };
        button("Добавить запись", [this] {add();});
        button("Удалить выбранную", [this] {remove();});
        button("Сохранить в файл", [this] {save();});
        button("Открыть файл", [this] {open();});
        button("Сводка по суммам", [this] {showSummary();});
        button("Путь журнала", [this] {
            qInfo() << "Запрошен путь журнала";
            QMessageBox::information(this, "Журнал", Logger::path());
        });
        list = new QListWidget(this);
        root->addWidget(list, 1);
        summary = new QLabel(this);
        status = new QLabel(this);
        root->addWidget(summary);
        root->addWidget(status);
        qInfo() << "Окно готово";
    }
private:
    void regex(int index, const QString &pattern)
    {
        field[index]->setValidator(new QRegularExpressionValidator(QRegularExpression(pattern), field[index]));
    }

    bool acceptable(int index, QString &s) const
    {
        int position = s.size();
        return field[index]->validator()->validate(s, position) == QValidator::Acceptable;
    }

    void refresh()
    {
        list->clear();
        summary->clear();
        for (const auto &item : rows) {
            const auto o = item.toObject();
            list->addItem(QString("%1 | %2 | %3 | %4 | возраст %5 | сумма %6")
                .arg(o["name"].toString(),o["email"].toString(),o["phone"].toString(),o["code"].toString())
                .arg(o["age"].toInt()).arg(locale.toString(o["amount"].toDouble(),'f',2)));
        }
    }

    void add()
    {
        QJsonObject record;
        for (int i = 0; i < 6; ++i) {
            QString s = field[i]->text();
            if (!acceptable(i, s)) {
                qWarning() << "Проверка не пройдена:" << names[i];
                status->setText("Проверьте поле: " + names[i]);
                QMessageBox::warning(this, "Проверка", status->text());
                return;
            }
            if (i == 3) record[keys[i]] = locale.toInt(s);
            else if (i == 4) record[keys[i]] = locale.toDouble(s);
            else record[keys[i]] = s;
        }
        rows.append(record);
        refresh();
        status->setText(QString("Добавлена запись, всего: %1").arg(rows.size()));
        qInfo() << "Добавлена запись:" << record["name"].toString() << record["code"].toString();
    }

    void remove()
    {
        const auto row = list->currentRow();
        if (row < 0 || row >= rows.size()) {
            qWarning() << "Удаление: строка не выбрана";
            status->setText("Выберите запись");
            return;
        }
        if (QMessageBox::question(this,"Удаление","Удалить выбранную запись?") != QMessageBox::Yes) {
            qInfo() << "Удаление отменено";
            return;
        }
        const auto o = rows.at(row).toObject();
        qInfo() << "Удалена запись:" << o["name"].toString() << o["code"].toString();
        rows.removeAt(row);
        refresh();
        status->setText("Запись удалена");
    }

    QString dataPath() const
    {
        return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("records.json");
    }

    void failure(const QString &path, const QString &message)
    {
        qCritical() << path << message;
        QMessageBox::warning(this,"Ошибка файла",message);
    }

    void save()
    {
        const auto path = QFileDialog::getSaveFileName(this,"Сохранить записи",dataPath(),"JSON (*.json)");
        if (path.isEmpty()) { qInfo() << "Сохранение отменено"; return; }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) { failure(path,file.errorString()); return; }
        const auto bytes = QJsonDocument(QJsonObject{{"formatVersion",1},{"records",rows}}).toJson();
        if (file.write(bytes) != bytes.size() || !file.commit()) { failure(path,file.errorString()); return; }
        qInfo() << "Сохранено:" << path << rows.size();
        status->setText("Сохранено: " + path);
    }

    void open()
    {
        const auto path = QFileDialog::getOpenFileName(this,"Открыть записи",dataPath(),"JSON (*.json)");
        if (path.isEmpty()) { qInfo() << "Открытие отменено"; return; }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) { failure(path,file.errorString()); return; }
        QJsonParseError err;
        const auto doc = QJsonDocument::fromJson(file.readAll(), &err);
        if (err.error != QJsonParseError::NoError) { failure(path,err.errorString()); return; }
        const auto root = doc.object();
        if (!doc.isObject() || root["formatVersion"].toInt() != 1 || !root["records"].isArray()) {
            failure(path,"Неверная структура JSON или версия файла");
            return;
        }
        QJsonArray loaded;
        int skipped = 0;
        for (const auto &item : root["records"].toArray()) {
            auto record = item.toObject();
            bool valid = item.isObject();
            for (int i = 0; valid && i < 6; ++i) {
                const auto v = record[keys[i]];
                if (i == 3) valid = v.isDouble() && v.toInt(-1) >= 1 && v.toInt(-1) <= 120;
                else if (i == 4) valid = v.isDouble() && v.toDouble() >= 0 && v.toDouble() <= 1000000;
                else {
                    auto s = v.toString();
                    valid = v.isString() && acceptable(i, s);
                    if (valid) record[keys[i]] = s;
                }
            }
            if (valid) loaded.append(record);
            else ++skipped;
        }
        rows = loaded;
        refresh();
        if (skipped) qWarning() << "Пропущено повреждённых записей:" << skipped;
        qInfo() << "Открыт файл:" << path << rows.size();
        status->setText(QString("Открыто: %1, пропущено: %2").arg(rows.size()).arg(skipped));
    }

    void showSummary()
    {
        QList<double> values;
        for (const auto &item : rows) values.append(item.toObject()["amount"].toDouble());
        Summary result;
        if (!summarize(values,&result)) { summary->setText("Нет данных для сводки"); return; }
        auto fmt = [this](double x) { return locale.toString(x,'f',2); };
        summary->setText(QString("Записей: %1 | сумма: %2 | среднее: %3 | минимум: %4 | максимум: %5")
            .arg(result.count).arg(fmt(result.sum),fmt(result.average),fmt(result.minimum),fmt(result.maximum)));
        qInfo() << "Сводка по записям:" << result.count;
    }

    void closeEvent(QCloseEvent *event) override
    {
        qInfo() << "Окно закрывается, записей:" << rows.size();
        event->accept();
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc,argv);
    app.setOrganizationName("University");
    app.setApplicationName("ValidationDemo");
    const bool logReady = Logger::install();
    if (logReady) qInfo() << "Журнал открыт:" << Logger::path();
    else qCritical() << "Не удалось открыть журнал:" << Logger::path();
#ifdef QT_NO_DEBUG
    qDebug() << "Сборка: Release";
#else
    qDebug() << "Сборка: Debug";
#endif
    Window window;
    window.show();
    const int result = app.exec();
    qInfo() << "Завершение:" << result;
    if (logReady) Logger::shutdown();
    return result;
}
