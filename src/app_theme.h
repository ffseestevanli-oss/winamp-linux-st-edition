// app_theme.h — colors for Preferences and the menus
//
// On KDE they come from the desktop's color scheme, which Qt reads into the
// application palette (also in the AppImage, whose own Qt cannot load Plasma's
// theme plugin). Elsewhere Winamp's own dark or light look is used, whichever
// the desktop prefers.
//
// The smaller windows (File Info, Jump to File and the like) do the same with a
// modern skin, but wear the skin's own colors with a classic one.
#pragma once

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPalette>
#include <QProxyStyle>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleOption>
#include <QStyleHints>
#include <QWidget>
#include <cmath>
#include "constants.h"
#include "winamp_bitmaps.h"

// Setting: "system", "skin", "dark" or "light"
inline constexpr const char *kLookKey = "look";

// Whether the player shows a modern skin now. (The separate equalizer window's
// g_isModernSkin is another matter: it always draws from the classic skin.)
inline bool g_modernSkinActive = false;

struct AppTheme {
    bool fromDesktop = false;
    bool classic = false;       // from a classic skin: square corners
    QColor window, text;        // the window itself and its labels
    QColor base, baseText;      // lists and text fields
    QColor button, buttonText;
    QColor accent, accentText;  // the selection

    static QColor mix(const QColor &a, const QColor &b, double share) {
        return QColor(qRound(a.red() + (b.red() - a.red()) * share),
                      qRound(a.green() + (b.green() - a.green()) * share),
                      qRound(a.blue() + (b.blue() - a.blue()) * share));
    }
    QColor divider;             // only if the skin names one
    QColor line() const { return divider.isValid() ? divider : mix(window, text, 0.22); }
    QColor faded() const { return mix(window, text, 0.6); }

    // `wanted`, or black or white where it could not be read on `back`
    static QColor readable(const QColor &wanted, const QColor &back) {
        const auto light = [](const QColor &c) {
            const auto part = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * part(c.redF()) + 0.7152 * part(c.greenF()) + 0.0722 * part(c.blueF()) + 0.05;
        };
        const double a = light(wanted), b = light(back);
        if (qMax(a, b) / qMin(a, b) >= 3.0) return wanted;
        return b > 0.18 ? QColor(Qt::black) : QColor(Qt::white);
    }

    // The colors of the classic skin in use. Skins made for Winamp 2.9 and later
    // have a dialog palette in genex.bmp. Older ones color only the playlist.
    static AppTheme fromClassicSkin() {
        const QString dir = WinampBitmaps::instance().basePath;
        const SkinPlaylistColors list = parsePleditTxt(dir);
        AppTheme t;
        t.classic = true;
        QImage genex;
        const QString genexFile = skinFile(dir, "genex.bmp");
        if (!genexFile.isEmpty()) genex.load(genexFile);
        if (genex.width() > 64) {
            t.base = genex.pixelColor(48, 0);
            t.baseText = genex.pixelColor(50, 0);
            t.window = genex.pixelColor(52, 0);
            t.text = genex.pixelColor(56, 0);
            t.accent = genex.pixelColor(60, 0);
            t.divider = genex.pixelColor(58, 0);
            t.button = genex.pixelColor(62, 0);
            t.buttonText = genex.pixelColor(64, 0);
        } else {
            t.base = list.normBg;
            t.baseText = t.text = t.buttonText = list.normal;
            t.window = mix(list.normBg, list.normal, 0.14);
            t.button = mix(list.normBg, list.normal, 0.26);
            t.accent = list.selectBg;
        }
        t.accentText = readable(list.current, t.accent);
        t.text = readable(t.text, t.window);
        t.baseText = readable(t.baseText, t.base);
        t.buttonText = readable(t.buttonText, t.button);
        return t;
    }

    static AppTheme forSmallWindows() { return g_modernSkinActive ? current() : fromClassicSkin(); }

    // KDE's kdeglobals holds the colors of the chosen scheme.
    static bool desktopHasColors() {
        if (!qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("KDE", Qt::CaseInsensitive))
            return false;
        const QStringList files = QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, "kdeglobals");
        for (const QString &path : files) {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly) && file.readAll().contains("[Colors:Window]"))
                return true;
        }
        return false;
    }

    static bool desktopPrefersLight() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light;
#else
        return false;
#endif
    }

    static AppTheme current() {
        const QString look = QSettings(configPath(), QSettings::IniFormat).value(kLookKey, "system").toString();
        if (look == "skin" && !g_modernSkinActive) return fromClassicSkin();
        AppTheme t;
        if (look != "dark" && look != "light" && desktopHasColors()) {
            const QPalette p = QApplication::palette();
            t.fromDesktop = true;
            t.window = p.color(QPalette::Window);
            t.base = p.color(QPalette::Base);
            t.text = p.color(QPalette::WindowText);
            t.baseText = p.color(QPalette::Text);
            t.button = p.color(QPalette::Button);
            t.buttonText = p.color(QPalette::ButtonText);
            t.accent = p.color(QPalette::Highlight);
            t.accentText = p.color(QPalette::HighlightedText);
            return t;
        }
        // The orange of Winamp's lightning bolt on the slate of its classic skin
        t.accent = QColor(0xf5, 0x9b, 0x1c);
        t.accentText = QColor(0x1a, 0x12, 0x04);
        if (look == "light" || (look != "dark" && desktopPrefersLight())) {
            t.window = QColor(0xec, 0xee, 0xf3);
            t.base = QColor(0xff, 0xff, 0xff);
            t.text = QColor(0x22, 0x24, 0x2c);
            t.button = QColor(0xfa, 0xfb, 0xfd);
        } else {
            t.window = QColor(0x26, 0x28, 0x35);
            t.base = QColor(0x16, 0x17, 0x20);
            t.text = QColor(0xdc, 0xdf, 0xea);
            t.button = QColor(0x34, 0x37, 0x48);
        }
        t.baseText = t.buttonText = t.text;
        return t;
    }

    QPalette palette() const {
        if (fromDesktop) return QApplication::palette();
        QPalette p(button, window);
        const auto set = [&p](QPalette::ColorRole role, const QColor &color, const QColor &back) {
            p.setColor(role, color);
            p.setColor(QPalette::Disabled, role, mix(back, color, 0.45));
        };
        set(QPalette::WindowText, text, window);
        set(QPalette::ToolTipText, text, window);
        set(QPalette::Text, baseText, base);
        set(QPalette::ButtonText, buttonText, button);
        p.setColor(QPalette::Base, base);
        p.setColor(QPalette::AlternateBase, mix(base, window, 0.5));
        p.setColor(QPalette::ToolTipBase, window);
        p.setColor(QPalette::PlaceholderText, mix(base, baseText, 0.6));
        p.setColor(QPalette::Highlight, accent);
        p.setColor(QPalette::HighlightedText, accentText);
        p.setColor(QPalette::Link, accent);
        return p;
    }

    QString fill(QString style) const {
        const QPair<const char *, QColor> names[] = {
            {"@window", window}, {"@baseText", baseText}, {"@base", base}, {"@text", text},
            {"@buttonText", buttonText}, {"@button", button}, {"@accentText", accentText}, {"@accent", accent},
            {"@line", line()},   {"@faded", faded()}, {"@hover", mix(base, accent, 0.25)},
            {"@listFaded", mix(base, baseText, 0.6)},
        };
        for (const auto &name : names)
            style.replace(QLatin1String(name.first), name.second.name());
        if (classic) style.replace("border-radius: 4px", "border-radius: 0");
        return style;
    }
};

// On while the window has its phone layout, where menus need room for a finger
inline bool g_roomyMenus = false;

// The room a window has on its screen, less some for a titlebar and panels
inline QSize waScreenRoom(const QWidget *window) {
    const QScreen *screen = window->screen();
    return screen ? screen->availableSize() - QSize(0, 40) : QSize(4096, 4096);
}

// Sizes a window, and makes it smaller where the screen is, such as on a phone.
inline void waSizeWindow(QWidget *window, const QSize &wanted, const QSize &minimum) {
    const QSize room = waScreenRoom(window);
    window->setMinimumSize(minimum.boundedTo(room));
    window->resize(wanted.boundedTo(room));
}

// Stylesheet for every menu of the player
static inline QString waMenuStyle() {
    const QString style = AppTheme::current().fill(QStringLiteral(
        "QMenu { background: @window; color: @text; border: 1px solid @line; padding: 4px 0; menu-scrollable: 1; }"
        "QMenu::item { background: transparent; color: @text; padding: 5px 28px 5px 30px; }"
        "QMenu::item:selected { background: @accent; color: @accentText; }"
        "QMenu::item:disabled { background: transparent; color: @faded; }"
        "QMenu::indicator { width: 14px; height: 14px; left: 8px; }"
        "QMenu::separator { height: 1px; background: @line; margin: 4px 8px; }"));
    return g_roomyMenus ? style + "QMenu::item { padding: 10px 28px 10px 30px; }" : style;
}

// Fusion with a flat check box in the accent color
class WinampDialogStyle : public QProxyStyle {
public:
    WinampDialogStyle() : QProxyStyle(QStringLiteral("Fusion")) {}

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override {
        if (metric == PM_IndicatorWidth || metric == PM_IndicatorHeight) return 17;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *p,
                       const QWidget *widget) const override {
        if (element != PE_IndicatorCheckBox) {
            QProxyStyle::drawPrimitive(element, option, p, widget);
            return;
        }
        const bool on = option->state & State_On;
        const QPalette &pal = option->palette;
        const bool hot = option->state & (State_MouseOver | State_HasFocus);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5);
        const QColor accent = pal.color(QPalette::Highlight);
        p->setPen(on || hot ? accent : AppTheme::mix(pal.color(QPalette::Window), pal.color(QPalette::WindowText), 0.45));
        p->setBrush(on ? accent : pal.color(QPalette::Base));
        p->drawRoundedRect(box, 3, 3);
        if (on) {
            p->setPen(QPen(pal.color(QPalette::HighlightedText), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const auto at = [&](double x, double y) {
                return QPointF(box.x() + box.width() * x, box.y() + box.height() * y);
            };
            const QPointF tick[] = {at(0.24, 0.52), at(0.43, 0.71), at(0.77, 0.30)};
            p->drawPolyline(tick, 3);
        }
        p->restore();
    }
};

// Colors a dialog and everything in it. Call it after its widgets exist, and
// again when the desktop's colors change.
static inline void waApplyTheme(QWidget *dialog, const AppTheme &theme = AppTheme::current()) {
    // Keep the desktop's own widget style, such as Breeze, where Qt could load it.
    const QString style = QApplication::style()->objectName().toLower();
    if ((style == "fusion" || style == "windows") && !dialog->property("waStyled").toBool()) {
        auto *own = new WinampDialogStyle;
        own->setParent(dialog);
        dialog->setStyle(own);
        for (QWidget *child : dialog->findChildren<QWidget *>())
            child->setStyle(own);
        dialog->setProperty("waStyled", true);
    }
    // Widgets with a style of their own do not inherit the dialog's palette.
    const QPalette palette = theme.palette();
    dialog->setPalette(palette);
    for (QWidget *child : dialog->findChildren<QWidget *>())
        child->setPalette(palette);
    dialog->setStyleSheet(theme.fill(QStringLiteral(
        // Message boxes opened from the dialog get the style but not the palette.
        "QDialog { background: @window; }"
        "QLabel, QCheckBox { color: @text; }"
        "QLabel:disabled, QCheckBox:disabled { color: @faded; }"
        "QLineEdit, QTextEdit { background: @base; color: @baseText; border: 1px solid @line; border-radius: 4px;"
        " padding: 4px; selection-background-color: @accent; selection-color: @accentText; }"
        "QLineEdit:focus, QTextEdit:focus { border-color: @accent; }"
        "QComboBox QLineEdit, QAbstractSpinBox QLineEdit { border: none; padding: 0; }"
        "QTabWidget::pane { border: 1px solid @line; border-radius: 4px; top: -1px; }"
        "QTabBar::tab { background: @button; color: @buttonText; border: 1px solid @line; padding: 5px 14px;"
        " margin-right: 2px; }"
        "QTabBar::tab:selected { background: @accent; color: @accentText; }"
        "QTreeWidget, QListWidget { background: @base; color: @baseText; border: 1px solid @line; border-radius: 4px;"
        " padding: 3px; outline: 0; show-decoration-selected: 1; }"
        "QTreeWidget::item, QListWidget::item { padding: 5px 4px; border: none; }"
        "QTreeWidget::item:hover, QListWidget::item:hover { background: @hover; }"
        "QTreeWidget::item:selected, QListWidget::item:selected,"
        "QTreeWidget::branch:selected { background: @accent; color: @accentText; }"
        "QListWidget::item:disabled { background: transparent; color: @listFaded; }"
        "QGroupBox { border: none; border-top: 1px solid @line; margin-top: 1.6em; padding-top: 8px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 0; color: @text; }"
        "QPushButton { background: @button; color: @buttonText; border: 1px solid @line; border-radius: 4px;"
        " padding: 5px 14px; }"
        "QPushButton:default { border-color: @accent; }"
        "QPushButton:hover, QPushButton:focus { border-color: @accent; }"
        "QPushButton:pressed { background: @accent; color: @accentText; }"
        "QPushButton:disabled { color: @faded; }"
        "#faded { color: @faded; }"
        "#preview { background: @base; color: @listFaded; border: 1px solid @line; border-radius: 4px; }")));
}
