#include "hotkeyfilter.h"
#include <QKeyEvent>

bool HotkeyFilter::eventFilter(QObject *, QEvent *event)
{
    if (event->type() != QEvent::KeyPress)
        return false;
    auto *key = static_cast<QKeyEvent *>(event);
    if (key->key() != Qt::Key_F || key->modifiers() != Qt::ControlModifier)
        return false;
    if (!key->isAutoRepeat())
        emit findRequested();
    return true;
}
