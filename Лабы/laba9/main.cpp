#include "fileparser.h"

#include <QtWidgets>
#include <QtConcurrent>

class Window : public QWidget
{
    Q_OBJECT
public:
    Window()
    {
        setWindowTitle("Парсинг файла");
        resize(620, 480);
        auto *layout = new QVBoxLayout(this);
        auto *files = new QHBoxLayout;
        auto *actions = new QHBoxLayout;
        path = new QLineEdit;
        path->setPlaceholderText("Путь к файлу UTF-8");
        open = new QPushButton("Обзор…");
        sample = new QPushButton("Создать тестовый файл");
        start = new QPushButton("Старт");
        stop = new QPushButton("Отмена");
        snapshot = new QPushButton("Снимок топ-слов");
        bar = new QProgressBar;
        status = new QLabel("Выберите файл.");
        result = new QTextEdit;
        result->setReadOnly(true);
        auto *probe = new QLineEdit;
        probe->setPlaceholderText("Поле для ввода во время парсинга");
        files->addWidget(path); files->addWidget(open); files->addWidget(sample);
        actions->addWidget(start); actions->addWidget(stop); actions->addWidget(snapshot);
        layout->addLayout(files); layout->addLayout(actions);
        layout->addWidget(bar); layout->addWidget(status); layout->addWidget(probe);
        layout->addWidget(result);
        busy(false);
        worker = new FileParser;
        worker->moveToThread(&thread);
        connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
        connect(this, &Window::startParsing, worker, &FileParser::parse, Qt::QueuedConnection);
        connect(worker, &FileParser::progress, this, [this](int value) {
            qInfo() << "[GUI] progress" << value << QThread::currentThread();
            bar->setValue(value);
        }, Qt::QueuedConnection);
        connect(worker, &FileParser::done, this, [this](int total, int unique, qint64 ms) {
            bar->setValue(100); busy(false);
            status->setText(QString("Слов: %1, уникальных: %2, время: %3 мс").arg(total).arg(unique).arg(ms));
            result->setPlainText(worker->top(20));
        }, Qt::QueuedConnection);
        connect(worker, &FileParser::cancelled, this, [this] {
            busy(false); status->setText("Отменено.");
        }, Qt::QueuedConnection);
        connect(worker, &FileParser::errorOccurred, this, [this](const QString &message) {
            busy(false); bar->setValue(0); status->setText(message);
            QMessageBox::warning(this, "Ошибка файла", message);
        }, Qt::QueuedConnection);
        connect(open, &QPushButton::clicked, this, [this] {
            const QString name = QFileDialog::getOpenFileName(this, "Выберите файл", {}, "Текст (*.txt);;Все файлы (*)");
            if (!name.isEmpty()) path->setText(name);
        });
        connect(sample, &QPushButton::clicked, this, &Window::generate);
        connect(start, &QPushButton::clicked, this, [this] {
            worker->reset();
            result->clear(); bar->setValue(0); busy(true);
            status->setText("Парсинг…"); emit startParsing(path->text().trimmed());
        });
        connect(stop, &QPushButton::clicked, this, [this] { worker->cancel(); });
        connect(snapshot, &QPushButton::clicked, this, [this] { result->setPlainText(worker->top(10)); });
        thread.start();
    }

    ~Window() override
    {
        qInfo() << "[SHUTDOWN] cancel -> quit -> wait";
        worker->cancel();
        thread.quit();
        thread.wait();
    }

signals:
    void startParsing(const QString &path);

private:
    void busy(bool on)
    {
        for (auto *button : {open, sample, start}) button->setEnabled(!on && !generating);
        stop->setEnabled(on); snapshot->setEnabled(on);
    }

    void generate()
    {
        const QString name = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                                 .filePath("sample_big.txt");
        generating = true; busy(false); status->setText("Создаётся файл…");
        auto *watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, name] {
            const QString error = watcher->result();
            watcher->deleteLater();
            generating = false; busy(false);
            if (error.isEmpty()) { path->setText(name); status->setText("Тестовый файл готов."); }
            else { status->setText(error); QMessageBox::warning(this, "Ошибка файла", error); }
        });
        watcher->setFuture(QtConcurrent::run([name] {
            QSaveFile file(name);
            if (!file.open(QIODevice::WriteOnly)) return file.errorString();
            const QByteArray line = "alpha beta gamma delta omega sigma log line sample text\n";
            for (int i = 0; i < 300000; ++i)
                if (file.write(line) != line.size()) return file.errorString();
            return file.commit() ? QString() : file.errorString();
        }));
    }

    QLineEdit *path;
    QPushButton *open, *sample, *start, *stop, *snapshot;
    QProgressBar *bar;
    QLabel *status;
    QTextEdit *result;
    QThread thread;
    FileParser *worker;
    bool generating = false;
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Window window;
    window.show();
    return app.exec();
}

#include "main.moc"
