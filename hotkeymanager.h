#ifndef HOTKEYMANAGER_H
#define HOTKEYMANAGER_H

#include "appsettings.h"

#include <QKeySequence>
#include <QObject>
#include <QString>
#include <QVector>

enum class HotkeyAction {
    ToggleLyric = 0,
    NextSlice,
    PrevSlice,
    AutoScroll,
    Count
};

struct HotkeyTableEntry {
    HotkeyAction action = HotkeyAction::ToggleLyric;
    QString name;
    QKeySequence sequence;
    bool registered = false;
};

enum class HotkeyConflictKind {
    None = 0,
    Empty,
    Internal,
    Blacklisted,
    External,
    Invalid
};

struct HotkeyConflict {
    HotkeyAction action = HotkeyAction::ToggleLyric;
    HotkeyConflictKind kind = HotkeyConflictKind::None;
    QString message;
    QKeySequence sequence;
};

struct HotkeyValidationResult {
    bool ok = true;
    QVector<HotkeyConflict> conflicts;

    QString primaryMessage() const
    {
        if (conflicts.isEmpty()) {
            return QString();
        }
        return conflicts.first().message;
    }
};

class HotkeyManager : public QObject
{
    Q_OBJECT

public:
    static HotkeyManager &instance();

    void ensureNativeWindow();
    void setShortcuts(const ShortcutSettings &shortcuts);
    const QVector<HotkeyTableEntry> &table() const { return table_; }

    HotkeyValidationResult validateAll(const ShortcutSettings &shortcuts) const;
    HotkeyValidationResult validateSequence(const QKeySequence &sequence,
                                           HotkeyAction selfAction,
                                           const ShortcutSettings &allShortcuts) const;

    QVector<HotkeyConflict> checkStartupConflicts(const ShortcutSettings &shortcuts);
    bool applyRegisteredHotkeys(const ShortcutSettings &shortcuts);

    static QString actionDisplayName(HotkeyAction action);
    static ShortcutSettings entriesToSettings(const QVector<HotkeyTableEntry> &entries);

signals:
    void hotkeyTriggered(HotkeyAction action);

private:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    void rebuildTable(const ShortcutSettings &shortcuts);
    void unregisterAll();
    bool registerEntry(HotkeyTableEntry &entry);
    bool isBlacklisted(const QKeySequence &sequence, QString *reason) const;
    bool probeExternalConflict(const QKeySequence &sequence, QString *reason) const;
    bool parseSequence(const QKeySequence &sequence, unsigned int *modifiers, unsigned int *virtualKey) const;

#ifdef Q_OS_WIN
    void *messageWindow_ = nullptr; // HotkeyMessageWindow*
    class NativeFilter;
    NativeFilter *filter_ = nullptr;
#endif

    QVector<HotkeyTableEntry> table_;
    ShortcutSettings activeShortcuts_;
};

#endif // HOTKEYMANAGER_H
