#ifndef HOTKEYUTILS_H
#define HOTKEYUTILS_H

#include <QKeySequence>

#ifdef Q_OS_WIN
#include <windows.h>

bool parseKeySequenceForRegisterHotKey(const QKeySequence &sequence, UINT *modifiers, UINT *virtualKey);
#endif

#endif // HOTKEYUTILS_H
