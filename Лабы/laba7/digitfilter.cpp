#include "digitfilter.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>

static bool digits(const QString &text)
{
    for (QChar ch : text)
        if (!ch.isDigit())
            return false;
    return true;
}

bool DigitFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        switch (key->key()) {
        case Qt::Key_Backspace: case Qt::Key_Delete:
        case Qt::Key_Left: case Qt::Key_Right:
        case Qt::Key_Up: case Qt::Key_Down:
        case Qt::Key_Home: case Qt::Key_End:
        case Qt::Key_Tab: case Qt::Key_Backtab:
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Escape:
            return false;
        }
        if (key->matches(QKeySequence::Paste)
            || (key->key() == Qt::Key_Insert && key->modifiers() == Qt::ShiftModifier)) {
            if (digits(QGuiApplication::clipboard()->text()))
                return false;
            emit blocked(tr("вставка: разрешены только цифры"));
            return true;
        }
        if (key->text().isEmpty() || (key->modifiers() & Qt::ControlModifier)
            || digits(key->text()))
            return false;
        emit blocked(tr("символ «%1»").arg(key->text()));
        return true;
    }
    if (event->type() == QEvent::InputMethod) {
        if (digits(static_cast<QInputMethodEvent *>(event)->commitString()))
            return false;
        emit blocked(tr("разрешены только цифры"));
        return true;
    }
    if (event->type() == QEvent::ContextMenu || event->type() == QEvent::Drop) {
        emit blocked(event->type() == QEvent::Drop ? tr("перетаскивание") : tr("контекстное меню"));
        return true;
    }
    if (event->type() == QEvent::MouseButtonPress) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        emit clicked(tr("%1: (%2, %3)").arg(watched->objectName())
            .arg(mouse->position().toPoint().x()).arg(mouse->position().toPoint().y()));
        if (mouse->button() == Qt::MiddleButton && QGuiApplication::clipboard()->supportsSelection()
            && !digits(QGuiApplication::clipboard()->text(QClipboard::Selection))) {
            emit blocked(tr("вставка средней кнопкой мыши"));
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}
