#include "hotkeyutils.h"

#include <QKeyCombination>
#include <QKeySequence>

#ifdef Q_OS_WIN

namespace {
UINT qtKeyToVirtualKey(int key)
{
    switch (key) {
    case Qt::Key_Up: return VK_UP;
    case Qt::Key_Down: return VK_DOWN;
    case Qt::Key_Left: return VK_LEFT;
    case Qt::Key_Right: return VK_RIGHT;
    case Qt::Key_Space: return VK_SPACE;
    case Qt::Key_Return: return VK_RETURN;
    case Qt::Key_Enter: return VK_RETURN;
    case Qt::Key_Escape: return VK_ESCAPE;
    case Qt::Key_Tab: return VK_TAB;
    case Qt::Key_Backspace: return VK_BACK;
    case Qt::Key_Delete: return VK_DELETE;
    case Qt::Key_Home: return VK_HOME;
    case Qt::Key_End: return VK_END;
    case Qt::Key_PageUp: return VK_PRIOR;
    case Qt::Key_PageDown: return VK_NEXT;
    case Qt::Key_BracketRight: return VK_OEM_6;
    case Qt::Key_BracketLeft: return VK_OEM_4;
    case Qt::Key_Comma: return VK_OEM_COMMA;
    case Qt::Key_Period: return VK_OEM_PERIOD;
    case Qt::Key_Minus: return VK_OEM_MINUS;
    case Qt::Key_Equal: return VK_OEM_PLUS;
    case Qt::Key_Semicolon: return VK_OEM_1;
    case Qt::Key_Apostrophe: return VK_OEM_7;
    case Qt::Key_QuoteLeft: return VK_OEM_3;
    case Qt::Key_Backslash: return VK_OEM_5;
    default:
        break;
    }

    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return static_cast<UINT>('A' + (key - Qt::Key_A));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return static_cast<UINT>('0' + (key - Qt::Key_0));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));
    }
    return 0;
}
} // namespace

bool parseKeySequenceForRegisterHotKey(const QKeySequence &sequence, UINT *modifiers, UINT *virtualKey)
{
    if (sequence.isEmpty() || modifiers == nullptr || virtualKey == nullptr) {
        return false;
    }

    const QKeyCombination combo = sequence[0];
    const Qt::KeyboardModifiers qtModifiers = combo.keyboardModifiers();
    const int key = combo.key();

    if (key == Qt::Key_unknown) {
        return false;
    }

    UINT winModifiers = 0;
    if (qtModifiers.testFlag(Qt::AltModifier)) {
        winModifiers |= MOD_ALT;
    }
    if (qtModifiers.testFlag(Qt::ControlModifier)) {
        winModifiers |= MOD_CONTROL;
    }
    if (qtModifiers.testFlag(Qt::ShiftModifier)) {
        winModifiers |= MOD_SHIFT;
    }
    if (qtModifiers.testFlag(Qt::MetaModifier)) {
        winModifiers |= MOD_WIN;
    }

    const UINT vk = qtKeyToVirtualKey(key);
    if (vk == 0) {
        return false;
    }

    *modifiers = winModifiers;
    *virtualKey = vk;
    return true;
}

#endif
