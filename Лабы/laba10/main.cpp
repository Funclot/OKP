#include <QtWidgets>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QSaveFile>
#include <QStorageInfo>
#include "projectdata.h"
#include <QStringConverter>

class Window : public QMainWindow {
    QFileSystemModel *model = new QFileSystemModel(this);
    QFileSystemWatcher watcher;
    QTreeView *tree = new QTreeView;
    QListWidget *items = new QListWidget;
    QLabel *info = new QLabel;
    QPlainTextEdit *journal = new QPlainTextEdit;
    QString folder;
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString jsonPath = QDir(dataDir).filePath("project.json");

    void log(const QString &message) {
        journal->appendPlainText(message);
        qInfo().noquote() << message;
    }
    void error(const QString &message) {
        log("[ERROR] " + message);
        QMessageBox::warning(this, "Ошибка", message);
    }
    QString selected() const {
        return tree->currentIndex().isValid() ? model->filePath(tree->currentIndex()) : folder;
    }
    QString actualSelection() const {
        return tree->currentIndex().isValid() ? selected() : QString();
    }
    void openFolder(const QString &path) {
        if (!QDir(path).exists()) { error("Каталог не найден."); return; }
        if (!QFileInfo(path).isReadable()) { error("Нет доступа к каталогу."); return; }
        if (!watcher.directories().isEmpty()) watcher.removePaths(watcher.directories());
        folder = QDir(path).absolutePath();
        tree->setRootIndex(model->setRootPath(folder));
        tree->setCurrentIndex(QModelIndex());
        watcher.addPath(folder);
        updateInfo();
    }
    void updateInfo() {
        QFileInfo f(selected());
        if (!f.exists()) { info->setText("Объект не найден."); return; }
        auto yes = [](bool value) { return value ? "да" : "нет"; };
        info->setText(QString("%1\n%2\nРазмер: %3\nИзменён: %4\nСоздан: %5\nЧтение: %6, запись: %7, исполнение: %8\nСвободно: %9")
            .arg(f.fileName(), QDir::toNativeSeparators(f.absoluteFilePath()),
                 f.isDir() ? QString("каталог, элементов: %1").arg(QDir(f.filePath()).entryList(QDir::AllEntries|QDir::NoDotAndDotDot).size()) : QLocale().formattedDataSize(f.size()),
                 f.lastModified().toString(Qt::ISODate), f.birthTime().toString(Qt::ISODate),
                 yes(f.isReadable()), yes(f.isWritable()), yes(f.isExecutable()),
                 QLocale().formattedDataSize(QStorageInfo(f.absolutePath()).bytesAvailable())));
    }
    QString askName(const QString &title, const QString &value = {}) {
        bool ok;
        QString name = QInputDialog::getText(this, title, "Имя:", QLineEdit::Normal, value, &ok).trimmed();
        if (!ok) return {};
        if (name.isEmpty() || name == "." || name == ".." || name.contains('/') || name.contains('\\')) {
            error("Укажите одно корректное имя.");
            return {};
        }
        return name;
    }
    void copyFile(const QString &path) {
        QFileInfo f(path);
        if (!f.isFile() || !f.isReadable()) { error("Файл не найден или недоступен."); return; }
        QString dest = QFileDialog::getSaveFileName(this, "Копировать файл", f.absolutePath() + "/копия_" + f.fileName(), {}, nullptr, QFileDialog::DontConfirmOverwrite);
        if (dest.isEmpty()) return;
        QFileInfo target(dest);
        if (target.absoluteFilePath().compare(f.absoluteFilePath(), Qt::CaseInsensitive) == 0) { error("Источник и назначение совпадают."); return; }
        if (target.isSymLink() || target.isDir()) { error("Выберите обычный файл назначения."); return; }
        if (target.exists() && QMessageBox::question(this, "Замена", "Заменить существующий файл?") != QMessageBox::Yes) return;
        QStorageInfo disk(target.absolutePath());
        if (disk.isValid() && disk.bytesAvailable() < f.size()) { error("На диске недостаточно места."); return; }
        QFile in(path);
        QSaveFile out(dest);
        if (!in.open(QIODevice::ReadOnly)) { error(in.errorString()); return; }
        if (!out.open(QIODevice::WriteOnly)) { error(out.errorString()); return; }
        while (!in.atEnd()) {
            const QByteArray part = in.read(65536);
            if (part.isEmpty() || out.write(part) != part.size()) { error(part.isEmpty() ? in.errorString() : out.errorString()); return; }
        }
        if (!out.commit()) { error(out.errorString()); return; }
        log("[COPY] " + dest);
    }
    void renameFile(const QString &path) {
        QFileInfo f(path);
        QString name = askName("Переименовать", f.fileName());
        if (name.isEmpty() || name == f.fileName()) return;
        QDir dir(f.absolutePath());
        const QFileInfo target(dir.filePath(name));
        if (target.exists() || target.isSymLink()) { error("Имя уже занято."); return; }
        if (!dir.rename(f.fileName(), name)) { error("Не удалось переименовать. Проверьте права доступа."); return; }
        log("[RENAME] " + name);
    }
    void removeFile(const QString &path) {
        QFileInfo f(path);
        if (!f.exists() && !f.isSymLink()) { error("Объект не найден."); return; }
        if (QMessageBox::question(this, "Удаление", "Удалить «" + f.fileName() + "»?" + (f.isDir() && !f.isSymLink() ? " Вложенные файлы также будут удалены." : QString()), QMessageBox::Yes|QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        QFile file(path);
        bool dir = f.isDir() && !f.isSymLink();
        if (!(dir ? QDir(path).removeRecursively() : file.remove())) {
            error(dir ? QString("Не удалось полностью удалить каталог.") : file.errorString()); return;
        }
        log("[DELETE] " + path);
    }
    QStringList values() const {
        QStringList result;
        for (int i = 0; i < items->count(); ++i) result << items->item(i)->text();
        return result;
    }
    void apply(const QStringList &list) {
        items->clear();
        items->addItems(list);
    }
    void watchJson() {
        if (QFileInfo::exists(jsonPath) && !watcher.files().contains(jsonPath)) watcher.addPath(jsonPath);
    }
    bool save() {
        QString message;
        if (!ProjectData::save(jsonPath, folder, values(), message)) {
            error(message);
            return false;
        }
        watchJson();
        log("[PROJECT] сохранён " + jsonPath);
        return true;
    }
    void load() {
        if (!QFileInfo::exists(jsonPath)) return;
        QString last, message;
        QStringList list;
        if (!ProjectData::load(jsonPath, last, list, message)) {
            error(message);
            return;
        }
        apply(list);
        if (!last.isEmpty() && QDir(last).exists() && QFileInfo(last).isReadable()) openFolder(last);
        watchJson();
        log("[PROJECT] восстановлен " + jsonPath);
    }
    void transfer(bool binary, bool writing) {
        QString filter = binary ? "Двоичный файл (*.fmd)" : "Текст (*.txt)";
        QString path = writing ? QFileDialog::getSaveFileName(this, "Экспорт", folder, filter)
                               : QFileDialog::getOpenFileName(this, "Импорт", folder, filter);
        if (path.isEmpty()) return;
        const quint32 magic = 0x464D4431;
        if (writing) {
            QSaveFile file(path);
            if (!file.open(QIODevice::WriteOnly)) { error(file.errorString()); return; }
            bool ok;
            if (binary) {
                QDataStream out(&file);
                out.setVersion(QDataStream::Qt_6_0);
                QStringList list = values();
                out << magic << quint32(1) << quint32(list.size());
                for (const auto &s : list) out << s;
                ok = out.status() == QDataStream::Ok;
            } else {
                QTextStream out(&file);
                out.setEncoding(QStringConverter::Utf8);
                out << "# FileManager 1\n";
                for (const auto &s : values()) out << s << '\n';
                out.flush();
                ok = out.status() == QTextStream::Ok;
            }
            if (!ok || !file.commit()) { error(file.errorString()); return; }
        } else {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) { error(file.errorString()); return; }
            QStringList list;
            if (binary) {
                QDataStream in(&file);
                in.setVersion(QDataStream::Qt_6_0);
                quint32 diskMagic, version, count;
                in >> diskMagic >> version >> count;
                if (in.status() != QDataStream::Ok || diskMagic != magic || version != 1 || count > 100000) {
                    error("Неверный формат FMD."); return;
                }
                for (quint32 i = 0; i < count && in.status() == QDataStream::Ok; ++i) {
                    QString s;
                    in >> s;
                    list << s;
                }
                if (in.status() != QDataStream::Ok) { error("Повреждённый файл FMD."); return; }
            } else {
                QTextStream in(&file);
                in.setEncoding(QStringConverter::Utf8);
                while (!in.atEnd()) {
                    auto s = in.readLine().trimmed();
                    if (!s.isEmpty() && !s.startsWith("# FileManager ")) list << s;
                }
                if (in.status() == QTextStream::ReadCorruptData || file.error() != QFile::NoError) {
                    error("Не удалось прочитать текст."); return;
                }
            }
            apply(list);
        }
        log((writing ? "[EXPORT] " : "[IMPORT] ") + path);
    }
protected:
    void closeEvent(QCloseEvent *event) override {
        if (save() || QMessageBox::question(this, "Проект", "Закрыть без сохранения?") == QMessageBox::Yes) event->accept();
        else event->ignore();
    }
public:
    Window() {
        setWindowTitle("Файловый менеджер");
        resize(1050, 670);
        auto *root = new QWidget;
        auto *main = new QVBoxLayout(root);
        auto *bar = new QHBoxLayout;
        main->addLayout(bar);
        auto *split = new QSplitter;
        main->addWidget(split, 1);
        split->addWidget(tree);
        auto *panel = new QWidget;
        auto *right = new QVBoxLayout(panel);
        split->addWidget(panel);
        split->setStretchFactor(0, 2);
        split->setStretchFactor(1, 1);
        right->addWidget(info);
        info->setTextFormat(Qt::PlainText);
        info->setWordWrap(true);
        info->setTextInteractionFlags(Qt::TextSelectableByMouse);
        right->addWidget(new QLabel("Элементы проекта"));
        right->addWidget(items, 1);
        auto *itemBar = new QHBoxLayout;
        right->addLayout(itemBar);
        journal->setReadOnly(true);
        journal->setMaximumHeight(140);
        main->addWidget(journal);
        setCentralWidget(root);
        tree->setModel(model);
        tree->setSortingEnabled(true);
        tree->sortByColumn(0, Qt::AscendingOrder);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        auto button = [this](QHBoxLayout *layout, const QString &title, auto action) {
            auto *b = new QPushButton(title);
            layout->addWidget(b);
            connect(b, &QPushButton::clicked, this, action);
        };
        button(bar, "Открыть папку", [this]{
            QString dir = QFileDialog::getExistingDirectory(this, "Открыть папку", folder);
            if (!dir.isEmpty()) openFolder(dir);
        });
        button(bar, "Вверх", [this]{ QDir dir(folder); if (dir.cdUp()) openFolder(dir.absolutePath()); });
        button(bar, "Новая папка", [this]{
            QDir dir(folder);
            QString name = askName("Новая папка");
            if (name.isEmpty()) return;
            if (QFileInfo(dir.filePath(name)).exists()) { error("Имя уже занято."); return; }
            if (!dir.mkdir(name)) { error("Не удалось создать каталог."); return; }
            log("[MKDIR] " + dir.filePath(name));
        });
        bar->addStretch();
        button(itemBar, "Добавить", [this]{
            bool ok;
            QString name = QInputDialog::getText(this, "Элемент", "Название:", QLineEdit::Normal, {}, &ok).trimmed();
            if (ok && !name.isEmpty()) items->addItem(name);
        });
        button(itemBar, "Удалить элемент", [this]{ delete items->takeItem(items->currentRow()); });
        button(itemBar, "Сохранить", [this]{ save(); });
        auto *formats = menuBar()->addMenu("Проект");
        formats->addAction("Экспорт TXT", this, [this]{ transfer(false, true); });
        formats->addAction("Импорт TXT", this, [this]{ transfer(false, false); });
        formats->addAction("Экспорт FMD", this, [this]{ transfer(true, true); });
        formats->addAction("Импорт FMD", this, [this]{ transfer(true, false); });
        connect(tree->selectionModel(), &QItemSelectionModel::currentChanged, this, [this]{ updateInfo(); });
        connect(tree, &QTreeView::doubleClicked, this, [this](const QModelIndex &index){
            QString path = model->filePath(index);
            if (QFileInfo(path).isDir()) openFolder(path);
        });
        connect(tree, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos){
            QModelIndex index = tree->indexAt(pos);
            if (!index.isValid()) return;
            tree->setCurrentIndex(index.siblingAtColumn(0));
            const QString path = actualSelection();
            QMenu menu(this);
            menu.addAction("Свойства", this, [this]{ updateInfo(); });
            auto *copy = menu.addAction("Копировать…", this, [this, path]{ copyFile(path); });
            copy->setEnabled(QFileInfo(path).isFile());
            menu.addAction("Переименовать…", this, [this, path]{ renameFile(path); });
            menu.addAction("Удалить", this, [this, path]{ removeFile(path); });
            menu.exec(tree->viewport()->mapToGlobal(pos));
        });
        connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path){
            log("[WATCH] каталог изменён: " + path);
            updateInfo();
        });
        connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path){
            log("[WATCH] файл проекта изменён: " + path);
            watchJson();
        });
        openFolder(QDir::homePath());
        load();
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("University");
    app.setApplicationName("OKPFileManager");
    Window window;
    window.show();
    return app.exec();
}
