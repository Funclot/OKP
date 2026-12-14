#include "files.h"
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

void showFiles(QWidget *parent, const QString &path)
{
    FadeDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Файлы проекта"));
    dialog.resize(700, 420);
    auto *layout = new QVBoxLayout(&dialog);
    auto *tree = new QTreeView(&dialog);
    auto *model = new QFileSystemModel(tree);
    tree->setModel(model);
    tree->setRootIndex(model->setRootPath(path));
    tree->setColumnWidth(0, 330);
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
    dialog.exec();
}
