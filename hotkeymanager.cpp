#include "hotkeymanager.h"
#include "hotkeyutils.h"

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QKeyCombination>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
constexpr int kHotkeyIdBase = 2001;
constexpr int kProbeHotkeyId = 2999;

int hotkeyNativeId(HotkeyAction action)
{
    return kHotkeyIdBase + static_cast<int>(action);
}

QString normalizeShortcutText(const QKeySequence &sequence)
{
    if (sequence.isEmpty()) {
        return {};
    }
    return sequence.toString(QKeySequence::PortableText).trimmed().toLower();
}

bool isSameShortcut(const QKeySequence &left, const QKeySequence &right)
{
    if (left.isEmpty() || right.isEmpty()) {
        return false;
    }
    if (left == right) {
        return true;
    }
    return normalizeShortcutText(left) == normalizeShortcutText(right);
}
} // namespace

#ifdef Q_OS_WIN
class HotkeyManager::NativeFilter : public QAbstractNativeEventFilter
{
public:
    explicit NativeFilter(HotkeyManager *manager)
        : manager_(manager)
    {}

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override
    {
        Q_UNUSED(result);
        if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
            return false;
        }
        auto *msg = static_cast<MSG *>(message);
        if (msg->message != WM_HOTKEY || manager_ == nullptr) {
            return false;
        }

        const int id = static_cast<int>(msg->wParam);
        for (int i = 0; i < static_cast<int>(HotkeyAction::Count); ++i) {
            if (id == hotkeyNativeId(static_cast<HotkeyAction>(i))) {
                emit manager_->hotkeyTriggered(static_cast<HotkeyAction>(i));
                return true;
            }
        }
        return false;
    }

private:
    HotkeyManager *manager_ = nullptr;
};

class HotkeyMessageWindow : public QWindow
{
public:
    explicit HotkeyMessageWindow()
    {
        setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        setGeometry(0, 0, 1, 1);
        create();
        HWND hwnd = reinterpret_cast<HWND>(winId());
        if (hwnd != nullptr) {
            ShowWindow(hwnd, SW_HIDE);
        }
    }
};
#endif

HotkeyManager &HotkeyManager::instance()
{
    static HotkeyManager manager;
    return manager;
}

HotkeyManager::HotkeyManager(QObject *parent)
    : QObject(parent)
{
    rebuildTable(ShortcutSettings::defaults());
}

HotkeyManager::~HotkeyManager()
{
    unregisterAll();
#ifdef Q_OS_WIN
    if (filter_ != nullptr && qApp != nullptr) {
        qApp->removeNativeEventFilter(filter_);
        delete filter_;
        filter_ = nullptr;
    }
    if (messageWindow_ != nullptr) {
        delete static_cast<HotkeyMessageWindow *>(messageWindow_);
        messageWindow_ = nullptr;
    }
#endif
}

QString HotkeyManager::actionDisplayName(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::ToggleLyric:
        return QObject::tr("显示/隐藏桌面歌词");
    case HotkeyAction::NextSlice:
        return QObject::tr("下一段");
    case HotkeyAction::PrevSlice:
        return QObject::tr("上一段");
    case HotkeyAction::AutoScroll:
        return QObject::tr("自动滚动开关");
    default:
        return QObject::tr("未知快捷键");
    }
}

ShortcutSettings HotkeyManager::entriesToSettings(const QVector<HotkeyTableEntry> &entries)
{
    ShortcutSettings settings;
    for (const HotkeyTableEntry &entry : entries) {
        switch (entry.action) {
        case HotkeyAction::ToggleLyric:
            settings.toggleLyric = entry.sequence;
            break;
        case HotkeyAction::NextSlice:
            settings.nextSlice = entry.sequence;
            break;
        case HotkeyAction::PrevSlice:
            settings.prevSlice = entry.sequence;
            break;
        case HotkeyAction::AutoScroll:
            settings.autoScroll = entry.sequence;
            break;
        default:
            break;
        }
    }
    return settings;
}

void HotkeyManager::rebuildTable(const ShortcutSettings &shortcuts)
{
    table_.clear();
    table_.append({HotkeyAction::ToggleLyric, actionDisplayName(HotkeyAction::ToggleLyric), shortcuts.toggleLyric, false});
    table_.append({HotkeyAction::NextSlice, actionDisplayName(HotkeyAction::NextSlice), shortcuts.nextSlice, false});
    table_.append({HotkeyAction::PrevSlice, actionDisplayName(HotkeyAction::PrevSlice), shortcuts.prevSlice, false});
    table_.append({HotkeyAction::AutoScroll, actionDisplayName(HotkeyAction::AutoScroll), shortcuts.autoScroll, false});
    activeShortcuts_ = shortcuts;
}

void HotkeyManager::ensureNativeWindow()
{
#ifdef Q_OS_WIN
    if (messageWindow_ == nullptr) {
        auto *window = new HotkeyMessageWindow;
        window->show();
        window->hide();
        messageWindow_ = window;
    }
    if (filter_ == nullptr && qApp != nullptr) {
        filter_ = new NativeFilter(this);
        qApp->installNativeEventFilter(filter_);
    }
#endif
}

void HotkeyManager::setShortcuts(const ShortcutSettings &shortcuts)
{
    applyRegisteredHotkeys(shortcuts);
}

bool HotkeyManager::parseSequence(const QKeySequence &sequence,
                                  unsigned int *modifiers,
                                  unsigned int *virtualKey) const
{
#ifdef Q_OS_WIN
    return parseKeySequenceForRegisterHotKey(sequence, modifiers, virtualKey);
#else
    Q_UNUSED(sequence);
    Q_UNUSED(modifiers);
    Q_UNUSED(virtualKey);
    return false;
#endif
}

bool HotkeyManager::isBlacklisted(const QKeySequence &sequence, QString *reason) const
{
    if (sequence.isEmpty()) {
        return false;
    }

    const QKeyCombination combo = sequence[0];
    const Qt::KeyboardModifiers mods = combo.keyboardModifiers();
    const int key = combo.key();

    if (mods.testFlag(Qt::MetaModifier)) {
        if (reason != nullptr) {
            *reason = tr("不能使用包含 Win 键的组合");
        }
        return true;
    }

    if (key == Qt::Key_F12) {
        if (reason != nullptr) {
            *reason = tr("F12 为系统保留键，不可用");
        }
        return true;
    }

    // 常见系统预留组合
    if (mods == Qt::AltModifier && key == Qt::Key_F4) {
        if (reason != nullptr) {
            *reason = tr("Alt+F4 为系统保留键，不可用");
        }
        return true;
    }
    if (mods == Qt::AltModifier && key == Qt::Key_Tab) {
        if (reason != nullptr) {
            *reason = tr("Alt+Tab 为系统保留键，不可用");
        }
        return true;
    }
    if (mods == Qt::AltModifier && key == Qt::Key_Escape) {
        if (reason != nullptr) {
            *reason = tr("Alt+Esc 为系统保留键，不可用");
        }
        return true;
    }
    if (mods == Qt::ControlModifier && key == Qt::Key_Escape) {
        if (reason != nullptr) {
            *reason = tr("Ctrl+Esc 为系统保留键，不可用");
        }
        return true;
    }
    if (mods == (Qt::ControlModifier | Qt::AltModifier)
        && (key == Qt::Key_Delete || key == Qt::Key_Backspace)) {
        if (reason != nullptr) {
            *reason = tr("Ctrl+Alt+Del 类组合为系统保留键，不可用");
        }
        return true;
    }
    if (key == Qt::Key_Print || key == Qt::Key_SysReq) {
        if (reason != nullptr) {
            *reason = tr("PrintScreen 为系统保留键，不可用");
        }
        return true;
    }

    // 阅读器本地翻页键（无修饰键）留给阅读区焦点，不可注册为全局桌面歌词热键
    if (mods == Qt::NoModifier
        || mods == Qt::KeypadModifier) {
        switch (key) {
        case Qt::Key_Left:
        case Qt::Key_Right:
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_Space:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
            if (reason != nullptr) {
                *reason = tr("方向键/空格/PageUp/PageDown 为阅读器本地翻页键（仅阅读区聚焦时生效），请使用带 Ctrl/Alt 的组合键");
            }
            return true;
        default:
            break;
        }
    }

    return false;
}

bool HotkeyManager::probeExternalConflict(const QKeySequence &sequence, QString *reason) const
{
#ifdef Q_OS_WIN
    unsigned int modifiers = 0;
    unsigned int virtualKey = 0;
    if (!parseSequence(sequence, &modifiers, &virtualKey)) {
        if (reason != nullptr) {
            *reason = tr("无法解析该快捷键");
        }
        return true;
    }

    HotkeyManager *self = const_cast<HotkeyManager *>(this);
    self->ensureNativeWindow();
    auto *window = static_cast<HotkeyMessageWindow *>(messageWindow_);
    if (window == nullptr) {
        if (reason != nullptr) {
            *reason = tr("热键服务未初始化");
        }
        return true;
    }

    HWND hwnd = reinterpret_cast<HWND>(window->winId());

    // 先临时注销本应用全部热键，避免把“自己已占用”误判成外部冲突
    struct RestoreGuard {
        HotkeyManager *manager = nullptr;
        ShortcutSettings shortcuts;
        bool armed = false;
        ~RestoreGuard()
        {
            if (armed && manager != nullptr) {
                manager->applyRegisteredHotkeys(shortcuts);
            }
        }
    } guard{self, activeShortcuts_, true};

    self->unregisterAll();

    SetLastError(0);
    const BOOL ok = RegisterHotKey(hwnd, kProbeHotkeyId, modifiers | MOD_NOREPEAT, virtualKey);
    if (!ok) {
        const DWORD error = GetLastError();
        UnregisterHotKey(hwnd, kProbeHotkeyId);
        if (error == ERROR_HOTKEY_ALREADY_REGISTERED // 1409
            || error == 1409) {
            if (reason != nullptr) {
                *reason = tr("该快捷键已被其他程序占用");
            }
            return true;
        }
        if (reason != nullptr) {
            *reason = tr("该快捷键当前不可用（错误码 %1）").arg(static_cast<qulonglong>(error));
        }
        return true;
    }

    UnregisterHotKey(hwnd, kProbeHotkeyId);
    return false;
#else
    Q_UNUSED(sequence);
    Q_UNUSED(reason);
    return false;
#endif
}

HotkeyValidationResult HotkeyManager::validateSequence(const QKeySequence &sequence,
                                                       HotkeyAction selfAction,
                                                       const ShortcutSettings &allShortcuts) const
{
    HotkeyValidationResult result;
    const QString selfName = actionDisplayName(selfAction);

    if (sequence.isEmpty()) {
        HotkeyConflict conflict;
        conflict.action = selfAction;
        conflict.kind = HotkeyConflictKind::Empty;
        conflict.sequence = sequence;
        conflict.message = tr("提示：%1 不能为空").arg(selfName);
        result.ok = false;
        result.conflicts.append(conflict);
        return result;
    }

    unsigned int modifiers = 0;
    unsigned int virtualKey = 0;
    if (!parseSequence(sequence, &modifiers, &virtualKey)) {
        HotkeyConflict conflict;
        conflict.action = selfAction;
        conflict.kind = HotkeyConflictKind::Invalid;
        conflict.sequence = sequence;
        conflict.message = tr("提示：%1 的快捷键无法识别").arg(selfName);
        result.ok = false;
        result.conflicts.append(conflict);
        return result;
    }

    QString blacklistReason;
    if (isBlacklisted(sequence, &blacklistReason)) {
        HotkeyConflict conflict;
        conflict.action = selfAction;
        conflict.kind = HotkeyConflictKind::Blacklisted;
        conflict.sequence = sequence;
        conflict.message = tr("提示：%1 — %2").arg(selfName, blacklistReason);
        result.ok = false;
        result.conflicts.append(conflict);
        return result;
    }

    const QVector<HotkeyTableEntry> draft = {
        {HotkeyAction::ToggleLyric, actionDisplayName(HotkeyAction::ToggleLyric), allShortcuts.toggleLyric, false},
        {HotkeyAction::NextSlice, actionDisplayName(HotkeyAction::NextSlice), allShortcuts.nextSlice, false},
        {HotkeyAction::PrevSlice, actionDisplayName(HotkeyAction::PrevSlice), allShortcuts.prevSlice, false},
        {HotkeyAction::AutoScroll, actionDisplayName(HotkeyAction::AutoScroll), allShortcuts.autoScroll, false},
    };

    for (const HotkeyTableEntry &entry : draft) {
        if (entry.action == selfAction) {
            continue;
        }
        if (isSameShortcut(sequence, entry.sequence)) {
            HotkeyConflict conflict;
            conflict.action = selfAction;
            conflict.kind = HotkeyConflictKind::Internal;
            conflict.sequence = sequence;
            conflict.message = tr("提示：「%1」与「%2」使用了相同快捷键 %3")
                                   .arg(selfName,
                                        entry.name,
                                        sequence.toString(QKeySequence::NativeText));
            result.ok = false;
            result.conflicts.append(conflict);
            return result;
        }
    }

    QString externalReason;
    if (probeExternalConflict(sequence, &externalReason)) {
        HotkeyConflict conflict;
        conflict.action = selfAction;
        conflict.kind = HotkeyConflictKind::External;
        conflict.sequence = sequence;
        conflict.message = tr("提示：%1 — %2（%3）")
                               .arg(selfName,
                                    externalReason,
                                    sequence.toString(QKeySequence::NativeText));
        result.ok = false;
        result.conflicts.append(conflict);
        return result;
    }

    return result;
}

HotkeyValidationResult HotkeyManager::validateAll(const ShortcutSettings &shortcuts) const
{
    HotkeyValidationResult result;
    const struct {
        HotkeyAction action;
        QKeySequence sequence;
    } items[] = {
        {HotkeyAction::ToggleLyric, shortcuts.toggleLyric},
        {HotkeyAction::NextSlice, shortcuts.nextSlice},
        {HotkeyAction::PrevSlice, shortcuts.prevSlice},
        {HotkeyAction::AutoScroll, shortcuts.autoScroll},
    };

    // 1) 空键 / 无法解析 / 黑名单 / 内部冲突
    for (int i = 0; i < 4; ++i) {
        const auto &item = items[i];
        if (item.sequence.isEmpty()) {
            HotkeyConflict conflict;
            conflict.action = item.action;
            conflict.kind = HotkeyConflictKind::Empty;
            conflict.sequence = item.sequence;
            conflict.message = tr("提示：%1 不能为空").arg(actionDisplayName(item.action));
            result.ok = false;
            result.conflicts.append(conflict);
            continue;
        }

        unsigned int modifiers = 0;
        unsigned int virtualKey = 0;
        if (!parseSequence(item.sequence, &modifiers, &virtualKey)) {
            HotkeyConflict conflict;
            conflict.action = item.action;
            conflict.kind = HotkeyConflictKind::Invalid;
            conflict.sequence = item.sequence;
            conflict.message = tr("提示：%1 的快捷键无法识别").arg(actionDisplayName(item.action));
            result.ok = false;
            result.conflicts.append(conflict);
            continue;
        }

        QString blacklistReason;
        if (isBlacklisted(item.sequence, &blacklistReason)) {
            HotkeyConflict conflict;
            conflict.action = item.action;
            conflict.kind = HotkeyConflictKind::Blacklisted;
            conflict.sequence = item.sequence;
            conflict.message = tr("提示：%1 — %2").arg(actionDisplayName(item.action), blacklistReason);
            result.ok = false;
            result.conflicts.append(conflict);
        }
    }

    for (int i = 0; i < 4; ++i) {
        for (int j = i + 1; j < 4; ++j) {
            if (isSameShortcut(items[i].sequence, items[j].sequence)) {
                HotkeyConflict conflict;
                conflict.action = items[i].action;
                conflict.kind = HotkeyConflictKind::Internal;
                conflict.sequence = items[i].sequence;
                conflict.message = tr("提示：「%1」与「%2」使用了相同快捷键 %3")
                                       .arg(actionDisplayName(items[i].action),
                                            actionDisplayName(items[j].action),
                                            items[i].sequence.toString(QKeySequence::NativeText));
                result.ok = false;
                result.conflicts.append(conflict);
            }
        }
    }

    if (!result.ok) {
        return result;
    }

    // 2) 外部冲突：只注销一次，逐个试探注册
#ifdef Q_OS_WIN
    HotkeyManager *self = const_cast<HotkeyManager *>(this);
    self->ensureNativeWindow();
    auto *window = static_cast<HotkeyMessageWindow *>(messageWindow_);
    if (window == nullptr) {
        HotkeyConflict conflict;
        conflict.kind = HotkeyConflictKind::Invalid;
        conflict.message = tr("提示：热键服务未初始化");
        result.ok = false;
        result.conflicts.append(conflict);
        return result;
    }

    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const ShortcutSettings restoreShortcuts = activeShortcuts_;
    bool anyRegistered = false;
    for (const HotkeyTableEntry &entry : table_) {
        if (entry.registered) {
            anyRegistered = true;
            break;
        }
    }
    self->unregisterAll();

    for (int i = 0; i < 4; ++i) {
        unsigned int modifiers = 0;
        unsigned int virtualKey = 0;
        if (!parseSequence(items[i].sequence, &modifiers, &virtualKey)) {
            continue;
        }

        SetLastError(0);
        const BOOL ok = RegisterHotKey(hwnd, kProbeHotkeyId + i, modifiers | MOD_NOREPEAT, virtualKey);
        if (!ok) {
            const DWORD error = GetLastError();
            if (error == ERROR_HOTKEY_ALREADY_REGISTERED || error == 1409) {
                HotkeyConflict conflict;
                conflict.action = items[i].action;
                conflict.kind = HotkeyConflictKind::External;
                conflict.sequence = items[i].sequence;
                conflict.message = tr("提示：%1 — 该快捷键已被其他程序占用（%2）")
                                       .arg(actionDisplayName(items[i].action),
                                            items[i].sequence.toString(QKeySequence::NativeText));
                result.ok = false;
                result.conflicts.append(conflict);
            } else {
                HotkeyConflict conflict;
                conflict.action = items[i].action;
                conflict.kind = HotkeyConflictKind::External;
                conflict.sequence = items[i].sequence;
                conflict.message = tr("提示：%1 — 该快捷键当前不可用（错误码 %2）")
                                       .arg(actionDisplayName(items[i].action))
                                       .arg(static_cast<qulonglong>(error));
                result.ok = false;
                result.conflicts.append(conflict);
            }
        } else {
            UnregisterHotKey(hwnd, kProbeHotkeyId + i);
        }
    }

    for (int i = 0; i < 4; ++i) {
        UnregisterHotKey(hwnd, kProbeHotkeyId + i);
    }
    if (anyRegistered) {
        self->applyRegisteredHotkeys(restoreShortcuts);
    }
#endif

    return result;
}

QVector<HotkeyConflict> HotkeyManager::checkStartupConflicts(const ShortcutSettings &shortcuts)
{
    const HotkeyValidationResult validation = validateAll(shortcuts);
    applyRegisteredHotkeys(shortcuts);
    return validation.conflicts;
}

void HotkeyManager::unregisterAll()
{
#ifdef Q_OS_WIN
    auto *window = static_cast<HotkeyMessageWindow *>(messageWindow_);
    HWND hwnd = window != nullptr ? reinterpret_cast<HWND>(window->winId()) : nullptr;
    for (HotkeyTableEntry &entry : table_) {
        if (entry.registered && hwnd != nullptr) {
            UnregisterHotKey(hwnd, hotkeyNativeId(entry.action));
            entry.registered = false;
        }
    }
#endif
}

bool HotkeyManager::registerEntry(HotkeyTableEntry &entry)
{
#ifdef Q_OS_WIN
    unsigned int modifiers = 0;
    unsigned int virtualKey = 0;
    if (!parseSequence(entry.sequence, &modifiers, &virtualKey)) {
        entry.registered = false;
        return false;
    }

    ensureNativeWindow();
    auto *window = static_cast<HotkeyMessageWindow *>(messageWindow_);
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const BOOL ok = RegisterHotKey(hwnd,
                                   hotkeyNativeId(entry.action),
                                   modifiers | MOD_NOREPEAT,
                                   virtualKey);
    entry.registered = ok == TRUE;
    return entry.registered;
#else
    Q_UNUSED(entry);
    return false;
#endif
}

bool HotkeyManager::applyRegisteredHotkeys(const ShortcutSettings &shortcuts)
{
    ensureNativeWindow();
    unregisterAll();
    rebuildTable(shortcuts);

    bool allOk = true;
    for (HotkeyTableEntry &entry : table_) {
        if (!registerEntry(entry)) {
            allOk = false;
        }
    }
    return allOk;
}
