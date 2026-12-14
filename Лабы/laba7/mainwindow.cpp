#include "mainwindow.h"
#include "digitfilter.h"
#include "hotkeyfilter.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDebug>
#include <QFile>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QShortcut>
#include <QTextStream>
#include <QHBoxLayout>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(tr("Фильтр событий"));
    resize(640, 450);
    auto *layout = new QVBoxLayout(this);
    auto *fields = new QHBoxLayout;
    number = new QLineEdit(this);
    number->setObjectName("digitEdit");
    number->setPlaceholderText(tr("Только цифры"));
    plain = new QLineEdit(this);
    plain->setPlaceholderText(tr("Обычное поле"));
    fields->addWidget(number);
    fields->addWidget(plain);
    layout->addLayout(fields);
    auto *check = new QCheckBox(tr("Фильтр цифр включён"), this);
    check->setChecked(true);
    layout->addWidget(check);
    auto *buttons = new QHBoxLayout;
    auto *save = new QPushButton(tr("Сохранить (Ctrl+S)"), this);
    auto *fresh = new QPushButton(tr("Новый (Ctrl+N)"), this);
    auto *find = new QPushButton(tr("Поиск (Ctrl+F)"), this);
    buttons->addWidget(save);
    buttons->addWidget(fresh);
    buttons->addWidget(find);
    buttons->addStretch();
    layout->addLayout(buttons);
    journal = new QPlainTextEdit(this);
    journal->setReadOnly(true);
    layout->addWidget(journal);
    status = new QLabel(this);
    status->setWordWrap(true);
    layout->addWidget(status);

    auto *filter = new DigitFilter(this);
    number->installEventFilter(filter);
    connect(filter, &DigitFilter::blocked, this, [this](const QString &reason) {
        status->setText(tr("Заблокировано: %1 (всего: %2)").arg(reason).arg(++blockedCount));
        log(tr("[BLOCK] %1").arg(reason));
    });
    connect(filter, &DigitFilter::clicked, this, [this](const QString &message) {
        log(tr("[MOUSE] %1").arg(message));
    });
    connect(check, &QCheckBox::toggled, this, [this, filter](bool on) {
        if (on)
            number->installEventFilter(filter);
        else
            number->removeEventFilter(filter);
        log(on ? tr("[FILTER] установлен") : tr("[FILTER] снят"));
    });

    auto *hotkey = new HotkeyFilter(this);
    qApp->installEventFilter(hotkey);
    connect(hotkey, &HotkeyFilter::findRequested, this, [this] {
        if (!finding) {
            log("[HOTKEY] Ctrl+F");
            findText();
        }
    });
    auto *saveKey = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_S), this);
    auto *newKey = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_N), this);
    saveKey->setContext(Qt::ApplicationShortcut);
    newKey->setContext(Qt::ApplicationShortcut);
    connect(saveKey, &QShortcut::activated, this, [this] { log("[HOTKEY] Ctrl+S"); saveSession(); });
    connect(newKey, &QShortcut::activated, this, [this] { newSession(); log("[HOTKEY] Ctrl+N"); });
    connect(save, &QPushButton::clicked, this, &MainWindow::saveSession);
    connect(fresh, &QPushButton::clicked, this, &MainWindow::newSession);
    connect(find, &QPushButton::clicked, this, &MainWindow::findText);
    log(tr("Готово. Фильтр установлен на числовое поле."));
}

void MainWindow::log(const QString &message)
{
    journal->appendPlainText(message);
    qDebug().noquote() << message;
}

bool MainWindow::saveSession()
{
    QFile file("session.txt");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        log(tr("[SAVE] Ошибка: %1").arg(file.errorString()));
        return false;
    }
    QTextStream out(&file);
    out << "digits: " << number->text() << "\nplain: " << plain->text()
        << "\nblocked: " << blockedCount << "\n--- journal ---\n" << journal->toPlainText();
    out.flush();
    if (out.status() != QTextStream::Ok) {
        log(tr("[SAVE] Ошибка записи"));
        return false;
    }
    log(tr("[SAVE] Сессия сохранена в session.txt"));
    return true;
}

void MainWindow::newSession()
{
    number->clear();
    plain->clear();
    journal->clear();
    status->clear();
    blockedCount = 0;
    log(tr("[NEW] Новая сессия"));
}

void MainWindow::findText()
{
    QScopedValueRollback<bool> guard(finding, true);
    bool ok = false;
    const auto text = QInputDialog::getText(this, tr("Поиск"), tr("Текст в журнале:"),
                                          QLineEdit::Normal, {}, &ok);
    if (!ok || text.isEmpty())
        return;
    auto cursor = journal->document()->find(text);
    if (cursor.isNull()) {
        log(tr("[FIND] Не найдено: %1").arg(text));
        return;
    }
    log(tr("[FIND] Найдено: %1").arg(text));
    journal->setFocus();
    journal->setTextCursor(cursor);
}

bool MainWindow::event(QEvent *event)
{
    if (event->type() == QEvent::WindowActivate)
        qDebug() << "[EVENT] WindowActivate";
    else if (event->type() == QEvent::WindowDeactivate)
        qDebug() << "[EVENT] WindowDeactivate";
    return QWidget::event(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    auto answer = QMessageBox::question(this, tr("Выход"), tr("Сохранить сессию перед выходом?"),
                                       QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (answer == QMessageBox::Cancel || (answer == QMessageBox::Yes && !saveSession())) {
        log(tr("[CLOSE] Отменено"));
        event->ignore();
    } else {
        log(tr("[CLOSE] Окно закрывается"));
        event->accept();
    }
}
