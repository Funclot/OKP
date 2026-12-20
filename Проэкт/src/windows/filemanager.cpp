#include "filemanager.h"
#include "effects.h"
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDateTime>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QItemSelectionModel>
#include <QMenu>
#include <QMessageBox>
#include <QSaveFile>
#include <QTreeView>
#include <QVBoxLayout>

bool writeRates(const QString &path, const QList<Rate> &rates, QString &error)
{
    QSaveFile file(path);
    const QByteArray data = makeJson(rates);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

// Показывает только каталог приложения и доступные для него операции с файлами.
namespace {
constexpr int FILE_DIALOG_WIDTH = 700;
constexpr int FILE_DIALOG_HEIGHT = 420;
constexpr int FILE_NAME_COLUMN_WIDTH = 330;
}

// Browse application data under the project directory without exposing other roots.
void showFiles(QWidget *parent, const QString &path)
{
    FadeDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Файлы проекта"));
    dialog.resize(FILE_DIALOG_WIDTH, FILE_DIALOG_HEIGHT);
    auto *layout = new QVBoxLayout(&dialog);
    auto *tree = new QTreeView(&dialog);
    auto *model = new QFileSystemModel(tree);
    tree->setModel(model);
    tree->setRootIndex(model->setRootPath(path));
    tree->setColumnWidth(0, FILE_NAME_COLUMN_WIDTH);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *details = new QLabel(QStringLiteral("Выберите файл."), &dialog);
    details->setWordWrap(true);
    layout->addWidget(tree);
    layout->addWidget(details);
    QObject::connect(tree->selectionModel(), &QItemSelectionModel::currentChanged, &dialog,
        [details, model](const QModelIndex &index) {
            if (!index.isValid()) return;
            const QFileInfo f = model->fileInfo(index);
            details->setText(QStringLiteral("%1 · %2 байт · %3 · чтение: %4 · запись: %5")
                .arg(f.fileName()).arg(f.size())
                .arg(f.lastModified().toString(QStringLiteral("dd.MM.yyyy hh:mm")),
                     f.isReadable() ? QStringLiteral("да") : QStringLiteral("нет"),
                     f.isWritable() ? QStringLiteral("да") : QStringLiteral("нет")));
        });
    QObject::connect(tree, &QTreeView::customContextMenuRequested, &dialog,
        [tree, model, &dialog](const QPoint &pos) {
            const QModelIndex index = tree->indexAt(pos);
            const QFileInfo item = model->fileInfo(index);
            if (!index.isValid() || !item.isFile()) return;
            QMenu menu(&dialog);
            auto *copy = menu.addAction(QStringLiteral("Копировать…"));
            auto *rename = menu.addAction(QStringLiteral("Переименовать…"));
            auto *remove = menu.addAction(QStringLiteral("Удалить"));
            // Открытый SQLite-файл нельзя переименовывать или удалять.
            if (item.fileName().startsWith(QStringLiteral("rates.sqlite"))) {
                rename->setEnabled(false);
                remove->setEnabled(false);
            }
            QAction *action = menu.exec(tree->viewport()->mapToGlobal(pos));
            QFile file(item.absoluteFilePath());
            bool ok = true;
            if (action == copy) {
                const QString dest = QFileDialog::getSaveFileName(&dialog, QStringLiteral("Копирование"),
                    item.dir().filePath(QStringLiteral("copy_") + item.fileName()));
                if (!dest.isEmpty()) ok = file.copy(dest);
            } else if (action == rename) {
                const QString name = QInputDialog::getText(&dialog, QStringLiteral("Переименование"),
                    QStringLiteral("Новое имя:"), QLineEdit::Normal, item.fileName());
                if (!name.isEmpty() && name != item.fileName()) {
                    if (QFileInfo(name).fileName() != name || name == "." || name == "..") {
                        QMessageBox::warning(&dialog, QStringLiteral("Ошибка"), QStringLiteral("Укажите только имя файла."));
                        return;
                    }
                    ok = file.rename(item.dir().filePath(name));
                }
            } else if (action == remove && QMessageBox::question(&dialog, QStringLiteral("Удаление"),
                QStringLiteral("Удалить %1?").arg(item.fileName())) == QMessageBox::Yes) ok = file.remove();
            if (!ok) QMessageBox::warning(&dialog, QStringLiteral("Ошибка"), file.errorString());
        });
    dialog.exec();
}
