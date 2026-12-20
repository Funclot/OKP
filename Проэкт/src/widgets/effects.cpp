#include "effects.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>

void NumericFilter::attach(QWidget *spin)
{
    if (auto *edit = spin->findChild<QLineEdit *>())
        edit->installEventFilter(new NumericFilter(edit));
}

// Оставляет разрешённый числовой ввод и системные сочетания клавиш.
bool NumericFilter::eventFilter(QObject *watched, QEvent *event)
{
    auto *edit = static_cast<QLineEdit *>(watched);
    if (event->type() == QEvent::MouseButtonPress)
        edit->setToolTip(QStringLiteral("Введите число, например 12,5."));
    if (event->type() == QEvent::Drop) return true;
    if (event->type() != QEvent::KeyPress) return false;
    const auto *key = static_cast<QKeyEvent *>(event);
    const bool paste = key->matches(QKeySequence::Paste);
    if (!paste && (key->text().isEmpty() || (key->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))))
        return false;
    if (!paste && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter ||
                   key->key() == Qt::Key_Backspace || key->key() == Qt::Key_Tab ||
                   key->key() == Qt::Key_Escape || key->key() == Qt::Key_Delete))
        return false;
    const QString text = paste ? QGuiApplication::clipboard()->text() : key->text();
    for (QChar ch : text)
        if (!ch.isDigit() && ch != edit->locale().decimalPoint()) return true;
    return false;
}

Spinner::Spinner(QWidget *parent) : QWidget(parent),
    m_spin(new QPropertyAnimation(this, "angle", this))
{
    setFixedSize(24, 24);
    m_spin->setStartValue(0);
    m_spin->setEndValue(360);
    m_spin->setDuration(850);
    m_spin->setLoopCount(-1);
    hide();
}

void Spinner::setAngle(int next)
{
    if (m_angle == next) return;
    m_angle = next;
    emit angleChanged();
    update();
}

void Spinner::setBusy(bool busy)
{
    setVisible(busy);
    if (busy) m_spin->start();
    else m_spin->stop();
}

void Spinner::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect().center());
    p.rotate(m_angle);
    p.setPen(QPen(palette().highlight().color(), 3, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(QRectF(-8, -8, 16, 16), 0, 245 * 16);
}

FadeDialog::FadeDialog(QWidget *parent) : QDialog(parent),
    m_fade(new QPropertyAnimation(this, "windowOpacity", this))
{
    m_fade->setDuration(170);
    m_fade->setEasingCurve(QEasingCurve::InOutQuad);
    connect(m_fade, &QPropertyAnimation::finished, this, [this] {
        if (m_closing) QDialog::done(result());
    });
}

void FadeDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    m_closing = false;
    setEnabled(true);
    setWindowOpacity(0);
    m_fade->setStartValue(0.0);
    m_fade->setEndValue(1.0);
    m_fade->start();
}

// Откладывает закрытие до конца анимации, если окно уже видно.
void FadeDialog::done(int code)
{
    if (m_closing) return;
    m_closing = true;
    setEnabled(false);
    setResult(code);
    m_fade->stop();
    m_fade->setStartValue(windowOpacity());
    m_fade->setEndValue(0.0);
    m_fade->start();
}

// Создаёт короткое необязательное уведомление поверх родительского окна.
void toast(QWidget *parent, const QString &message)
{
    if (auto *old = parent->findChild<QLabel *>(QStringLiteral("toast"), Qt::FindDirectChildrenOnly))
        old->deleteLater();
    auto *label = new QLabel(message, parent);
    label->setObjectName(QStringLiteral("toast"));
    label->setStyleSheet(QStringLiteral("background:#235b87; color:white; padding:7px; border-radius:4px"));
    label->adjustSize();
    auto *opacity = new QGraphicsOpacityEffect(label);
    label->setGraphicsEffect(opacity);
    auto *sequence = new QSequentialAnimationGroup(label);
    auto *enter = new QParallelAnimationGroup;
    const QPoint target(qMax(0, parent->width() - label->width() - 12), 8);
    auto *move = new QPropertyAnimation(label, "pos");
    move->setDuration(200);
    move->setStartValue(QPoint(parent->width(), 8));
    move->setEndValue(target);
    move->setEasingCurve(QEasingCurve::OutQuad);
    auto *fade = new QPropertyAnimation(opacity, "opacity");
    fade->setDuration(200);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    enter->addAnimation(move);
    enter->addAnimation(fade);
    sequence->addAnimation(enter);
    sequence->addPause(1400);
    auto *leave = new QPropertyAnimation(opacity, "opacity");
    leave->setDuration(230);
    leave->setStartValue(1.0);
    leave->setEndValue(0.0);
    sequence->addAnimation(leave);
    QObject::connect(sequence, &QSequentialAnimationGroup::finished, label, &QLabel::deleteLater);
    label->move(parent->width(), 8);
    label->show();
    label->raise();
    sequence->start();
}
