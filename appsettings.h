#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QColor>
#include <QKeySequence>
#include <QSettings>
#include <QtGlobal>

struct DesktopLyricSettings {
    bool enabled = true;
    bool alwaysOnTop = true;
    bool mousePassThrough = true;
    int opacityPercent = 80;
    int fontSize = 24;
    int lineSpacing = 10;
    int displayMode = 1;
    int multiLineCount = 3;
    int dualLineLayout = 1;
    int posX = 260;
    int posY = 80;
    QColor textColor{255, 255, 255};
    QColor bgColor{15, 23, 42};

    int visibleLineCount() const
    {
        switch (displayMode) {
        case 1:
            return 2;
        case 2:
            return qBound(3, multiLineCount, 5);
        default:
            return 1;
        }
    }

    static DesktopLyricSettings defaults() { return DesktopLyricSettings{}; }

    void save(QSettings &settings) const
    {
        settings.beginGroup(QStringLiteral("desktopLyric"));
        settings.setValue(QStringLiteral("enabled"), enabled);
        settings.setValue(QStringLiteral("alwaysOnTop"), alwaysOnTop);
        settings.setValue(QStringLiteral("mousePassThrough"), mousePassThrough);
        settings.setValue(QStringLiteral("opacityPercent"), opacityPercent);
        settings.setValue(QStringLiteral("fontSize"), fontSize);
        settings.setValue(QStringLiteral("lineSpacing"), lineSpacing);
        settings.setValue(QStringLiteral("displayMode"), displayMode);
        settings.setValue(QStringLiteral("multiLineCount"), multiLineCount);
        settings.setValue(QStringLiteral("dualLineLayout"), dualLineLayout);
        settings.setValue(QStringLiteral("posX"), posX);
        settings.setValue(QStringLiteral("posY"), posY);
        settings.setValue(QStringLiteral("textColor"), textColor.name(QColor::HexArgb));
        settings.setValue(QStringLiteral("bgColor"), bgColor.name(QColor::HexRgb));
        settings.endGroup();
    }

    static DesktopLyricSettings load(QSettings &settings)
    {
        DesktopLyricSettings value;
        settings.beginGroup(QStringLiteral("desktopLyric"));
        value.enabled = settings.value(QStringLiteral("enabled"), true).toBool();
        value.alwaysOnTop = settings.value(QStringLiteral("alwaysOnTop"), true).toBool();
        value.mousePassThrough = settings.value(QStringLiteral("mousePassThrough"), true).toBool();
        value.opacityPercent = settings.value(QStringLiteral("opacityPercent"), 80).toInt();
        value.fontSize = qBound(settings.value(QStringLiteral("fontSize"), 24).toInt(), 12, 30);
        value.lineSpacing = settings.value(QStringLiteral("lineSpacing"), 10).toInt();
        value.displayMode = settings.value(QStringLiteral("displayMode"), 1).toInt();
        value.multiLineCount = settings.value(QStringLiteral("multiLineCount"), 3).toInt();
        value.dualLineLayout = settings.value(QStringLiteral("dualLineLayout"), 1).toInt();
        value.posX = settings.value(QStringLiteral("posX"), 260).toInt();
        value.posY = settings.value(QStringLiteral("posY"), 80).toInt();
        value.textColor = QColor(settings.value(QStringLiteral("textColor"), QStringLiteral("#FFFFFFFF")).toString());
        value.bgColor = QColor(settings.value(QStringLiteral("bgColor"), QStringLiteral("#0f172a")).toString());
        settings.endGroup();
        return value;
    }
};

struct ReadingTypographySettings {
    QString fontFamily = QStringLiteral("Microsoft YaHei");
    int fontSize = 18;
    double lineHeight = 1.5;
    int paragraphSpacing = 15;
    int pageWidthMode = 1;
    int themeMode = 1;

    static ReadingTypographySettings defaults() { return ReadingTypographySettings{}; }

    void save(QSettings &settings) const
    {
        settings.beginGroup(QStringLiteral("reading"));
        settings.setValue(QStringLiteral("fontFamily"), fontFamily);
        settings.setValue(QStringLiteral("fontSize"), fontSize);
        settings.setValue(QStringLiteral("lineHeight"), lineHeight);
        settings.setValue(QStringLiteral("paragraphSpacing"), paragraphSpacing);
        settings.setValue(QStringLiteral("pageWidthMode"), pageWidthMode);
        settings.setValue(QStringLiteral("themeMode"), themeMode);
        settings.endGroup();
    }

    static ReadingTypographySettings load(QSettings &settings)
    {
        ReadingTypographySettings value;
        settings.beginGroup(QStringLiteral("reading"));
        value.fontFamily = settings.value(QStringLiteral("fontFamily"), value.fontFamily).toString();
        value.fontSize = qBound(settings.value(QStringLiteral("fontSize"), value.fontSize).toInt(), 12, 30);
        value.lineHeight = settings.value(QStringLiteral("lineHeight"), value.lineHeight).toDouble();
        value.paragraphSpacing = settings.value(QStringLiteral("paragraphSpacing"), value.paragraphSpacing).toInt();
        value.pageWidthMode = settings.value(QStringLiteral("pageWidthMode"), value.pageWidthMode).toInt();
        value.themeMode = settings.value(QStringLiteral("themeMode"), 1).toInt();
        settings.endGroup();
        return value;
    }
};

struct ShortcutSettings {
    QKeySequence toggleLyric = QKeySequence(QStringLiteral("Ctrl+]"));
    QKeySequence nextSlice = QKeySequence(QStringLiteral("Ctrl+Down"));
    QKeySequence prevSlice = QKeySequence(QStringLiteral("Ctrl+Up"));
    QKeySequence autoScroll = QKeySequence(QStringLiteral("Ctrl+Space"));

    static ShortcutSettings defaults() { return ShortcutSettings{}; }

    void save(QSettings &settings) const
    {
        settings.beginGroup(QStringLiteral("shortcuts"));
        settings.setValue(QStringLiteral("toggleLyric"), toggleLyric.toString());
        settings.setValue(QStringLiteral("nextSlice"), nextSlice.toString());
        settings.setValue(QStringLiteral("prevSlice"), prevSlice.toString());
        settings.setValue(QStringLiteral("autoScroll"), autoScroll.toString());
        settings.endGroup();
    }

    static ShortcutSettings load(QSettings &settings)
    {
        ShortcutSettings value;
        settings.beginGroup(QStringLiteral("shortcuts"));
        value.toggleLyric = QKeySequence(settings.value(QStringLiteral("toggleLyric"), value.toggleLyric.toString()).toString());
        value.nextSlice = QKeySequence(settings.value(QStringLiteral("nextSlice"), value.nextSlice.toString()).toString());
        value.prevSlice = QKeySequence(settings.value(QStringLiteral("prevSlice"), value.prevSlice.toString()).toString());
        value.autoScroll = QKeySequence(settings.value(QStringLiteral("autoScroll"), value.autoScroll.toString()).toString());
        settings.endGroup();
        return value;
    }
};

struct AppSettings {
    DesktopLyricSettings desktopLyric;
    ReadingTypographySettings reading;
    ShortcutSettings shortcuts;

    static AppSettings defaults()
    {
        AppSettings settings;
        settings.desktopLyric = DesktopLyricSettings::defaults();
        settings.reading = ReadingTypographySettings::defaults();
        settings.shortcuts = ShortcutSettings::defaults();
        return settings;
    }

    void save() const
    {
        QSettings settings;
        desktopLyric.save(settings);
        reading.save(settings);
        shortcuts.save(settings);
    }

    static AppSettings load()
    {
        QSettings settings;
        AppSettings value;
        value.desktopLyric = DesktopLyricSettings::load(settings);
        value.reading = ReadingTypographySettings::load(settings);
        value.shortcuts = ShortcutSettings::load(settings);
        return value;
    }
};

#endif // APPSETTINGS_H
