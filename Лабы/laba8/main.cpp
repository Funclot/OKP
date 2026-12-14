#include <QtWidgets>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QParallelAnimationGroup>

#include "spinner.h"
#include "fadedialog.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QWidget window;
    window.setWindowTitle("Анимированный индикатор загрузки");
    auto *layout = new QVBoxLayout(&window);
    auto *stage = new QFrame(&window);
    stage->setFixedSize(620, 250);
    stage->setStyleSheet("QFrame {background: #f5f6fa; border: 1px solid #dcdde1;}");
    layout->addWidget(stage, 0, Qt::AlignHCenter);
    auto *box = new QWidget(stage);
    box->setStyleSheet("background: #e67e22; border-radius: 8px;");
    const QRect home(20, 20, 90, 90);
    const QRect far(460, 110, 140, 120);
    box->setGeometry(home);
    auto *spinner = new Spinner(stage);
    spinner->move((stage->width() - 96) / 2, (stage->height() - 96) / 2);
    auto *note = new QLabel("Операция завершена", stage);
    note->setStyleSheet("background: #2e7d59; color: white; padding: 8px;");
    note->adjustSize();
    auto *effect = new QGraphicsOpacityEffect(note);
    note->setGraphicsEffect(effect);
    note->hide();
    auto *dialog = new FadeDialog(&window);
    auto *row1 = new QHBoxLayout;
    auto *row2 = new QHBoxLayout;
    layout->addLayout(row1);
    layout->addLayout(row2);
    auto button = [&](QHBoxLayout *row, const QString &name) {
        auto *b = new QPushButton(name, &window);
        row->addWidget(b);
        return b;
    };
    auto *spinButton = button(row1, "Спиннер: старт/стоп");
    auto *colorButton = button(row1, "Цвет спиннера");
    auto *boxButton = button(row1, "Геометрия бокса");
    auto *curves = new QComboBox(&window);
    curves->addItems({"Linear", "InOutQuad", "OutBounce", "OutElastic"});
    curves->setCurrentIndex(1);
    row1->addWidget(curves);
    auto *groupButton = button(row2, "Группа анимаций");
    auto *dialogButton = button(row2, "Диалог");
    auto *noteButton = button(row2, "Уведомление");
    auto *probe = new QLineEdit(&window);
    probe->setPlaceholderText("Можно вводить текст во время анимаций");
    layout->addWidget(probe);
    auto *log = new QPlainTextEdit(&window);
    log->setReadOnly(true);
    layout->addWidget(log);
    auto write = [log](const QString &message) {
        log->appendPlainText(message);
        qInfo().noquote() << message;
    };
    QObject::connect(spinButton, &QPushButton::clicked, &window, [=] {
        spinner->toggle();
        write(spinner->running() ? "[SPIN] Запуск" : "[SPIN] Остановка");
    });
    bool red = false;
    QObject::connect(colorButton, &QPushButton::clicked, &window, [=, &red] {
        red = !red;
        animate(spinner, "spinColor", spinner->spinColor(), QColor(red ? "#e74c3c" : "#3498db"), 550)
            ->start(QAbstractAnimation::DeleteWhenStopped);
        write("[COLOR] Меняем цвет индикатора");
    });
    bool moved = false;
    auto lockBox = [=](bool enabled) { boxButton->setEnabled(enabled); groupButton->setEnabled(enabled); };
    QObject::connect(boxButton, &QPushButton::clicked, &window, [=, &moved, &window] {
        const QEasingCurve::Type types[] = {QEasingCurve::Linear, QEasingCurve::InOutQuad,
                                           QEasingCurve::OutBounce, QEasingCurve::OutElastic};
        moved = !moved;
        lockBox(false);
        auto *a = animate(box, "geometry", box->geometry(), moved ? far : home, 750,
                          types[curves->currentIndex()]);
        QObject::connect(a, &QPropertyAnimation::finished, &window, [=] { lockBox(true); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
        write("[GEOM] " + curves->currentText());
    });
    QObject::connect(groupButton, &QPushButton::clicked, &window, [=, &moved, &window] {
        auto *group = new QSequentialAnimationGroup(&window);
        auto phase = [=](const QRect &from, const QRect &to) {
            auto *parallel = new QParallelAnimationGroup;
            parallel->addAnimation(animate(box, "pos", from.topLeft(), to.topLeft(), 650));
            parallel->addAnimation(animate(box, "size", from.size(), to.size(), 650));
            group->addAnimation(parallel);
        };
        const QRect start = box->geometry();
        const QRect target = moved ? home : far;
        phase(start, target);
        group->addPause(500);
        phase(target, start);
        lockBox(false);
        QObject::connect(group, &QSequentialAnimationGroup::finished, &window, [=] {
            lockBox(true);
            write("[GROUP] Последовательность завершена");
        });
        group->start(QAbstractAnimation::DeleteWhenStopped);
        write("[GROUP] Движение и размер → пауза → возврат");
    });
    QObject::connect(dialogButton, &QPushButton::clicked, &window, [=] {
        dialog->showAnimated();
        write("[DIALOG] Появление окна");
    });
    QObject::connect(noteButton, &QPushButton::clicked, &window, [=] {
        noteButton->setEnabled(false);
        const QPoint start(stage->width(), 12);
        const QPoint end(stage->width() - note->width() - 12, 12);
        note->move(start);
        note->raise();
        effect->setOpacity(1);
        note->show();
        auto *group = new QSequentialAnimationGroup(stage);
        group->addAnimation(animate(note, "pos", start, end, 320, QEasingCurve::OutCubic));
        group->addPause(1000);
        group->addAnimation(animate(effect, "opacity", 1.0, 0.0, 300));
        QObject::connect(group, &QSequentialAnimationGroup::finished, stage, [=] {
            note->hide();
            noteButton->setEnabled(true);
            write("[NOTIFY] Уведомление скрыто");
        });
        group->start(QAbstractAnimation::DeleteWhenStopped);
        write("[NOTIFY] Показ уведомления");
    });
    window.resize(650, 540);
    window.show();
    return app.exec();
}


