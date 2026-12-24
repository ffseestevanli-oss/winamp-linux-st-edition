// app_theme.h — colors for Preferences and the menus
//
// On KDE they come from the desktop's color scheme, which Qt reads into the
// application palette (also in the AppImage, whose own Qt cannot load Plasma's
// theme plugin). Elsewhere Winamp's own dark or light look is used, whichever
// the desktop prefers.
#pragma once

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPalette>
#include <QProxyStyle>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleOption>
#include <QStyleHints>
#include <QWidget>
#include "constants.h"

// Setting: "system", "dark" or "light"
inline constexpr const char *kLookKey = "look";

struct AppTheme {
    bool fromDesktop = false;
    QColor window, base, text, button, accent, accentText;

    static QColor mix(const QColor &a, const QColor &b, double share) {
        return QColor(qRound(a.red() + (b.red() - a.red()) * share),
                      qRound(a.green() + (b.green() - a.green()) * share),
                      qRound(a.blue() + (b.blue() - a.blue()) * share));
    }
    QColor line() const { return mix(window, text, 0.22); }
    QColor faded() const { return mix(window, text, 0.6); }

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
        AppTheme t;
        if (look != "dark" && look != "light" && desktopHasColors()) {
            const QPalette p = QApplication::palette();
            t.fromDesktop = true;
            t.window = p.color(QPalette::Window);
            t.base = p.color(QPalette::Base);
            t.text = p.color(QPalette::WindowText);
            t.button = p.color(QPalette::Button);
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
        return t;
    }

    QPalette palette() const {
        if (fromDesktop) return QApplication::palette();
        QPalette p(button, window);
        for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText}) {
            p.setColor(role, text);
            p.setColor(QPalette::Disabled, role, mix(window, text, 0.4));
        }
        p.setColor(QPalette::Base, base);
        p.setColor(QPalette::AlternateBase, mix(base, window, 0.5));
        p.setColor(QPalette::ToolTipBase, window);
        p.setColor(QPalette::PlaceholderText, faded());
        p.setColor(QPalette::Highlight, accent);
        p.setColor(QPalette::HighlightedText, accentText);
        p.setColor(QPalette::Link, accent);
        return p;
    }

    QString fill(QString style) const {
        const QPair<const char *, QColor> names[] = {
            {"@window", window}, {"@base", base},     {"@text", text},
            {"@button", button}, {"@accentText", accentText}, {"@accent", accent},
            {"@line", line()},   {"@faded", faded()}, {"@hover", mix(window, accent, 0.25)},
        };
        for (const auto &name : names)
            style.replace(QLatin1String(name.first), name.second.name());
        return style;
    }
};

// Stylesheet for every menu of the player
static inline QString waMenuStyle() {
    return AppTheme::current().fill(QStringLiteral(
        "QMenu { background: @window; color: @text; border: 1px solid @line; padding: 4px 0; menu-scrollable: 1; }"
        "QMenu::item { background: transparent; color: @text; padding: 5px 28px 5px 30px; }"
        "QMenu::item:selected { background: @accent; color: @accentText; }"
        "QMenu::item:disabled { background: transparent; color: @faded; }"
        "QMenu::indicator { width: 14px; height: 14px; left: 8px; }"
        "QMenu::separator { height: 1px; background: @line; margin: 4px 8px; }"));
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
static inline void waApplyTheme(QWidget *dialog) {
    const AppTheme theme = AppTheme::current();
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
        "QTreeWidget, QListWidget { background: @base; color: @text; border: 1px solid @line; border-radius: 4px;"
        " padding: 3px; outline: 0; show-decoration-selected: 1; }"
        "QTreeWidget::item, QListWidget::item { padding: 5px 4px; border: none; }"
        "QTreeWidget::item:hover, QListWidget::item:hover { background: @hover; }"
        "QTreeWidget::item:selected, QListWidget::item:selected,"
        "QTreeWidget::branch:selected { background: @accent; color: @accentText; }"
        "QListWidget::item:disabled { background: transparent; color: @faded; }"
        "QGroupBox { border: none; border-top: 1px solid @line; margin-top: 1.6em; padding-top: 8px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 0; color: @text; }"
        "QPushButton { background: @button; color: @text; border: 1px solid @line; border-radius: 4px;"
        " padding: 5px 14px; }"
        "QPushButton:hover, QPushButton:focus { border-color: @accent; }"
        "QPushButton:pressed { background: @accent; color: @accentText; }"
        "QPushButton:disabled { color: @faded; }"
        "#faded { color: @faded; }"
        "#preview { background: @base; color: @faded; border: 1px solid @line; border-radius: 4px; }")));
}
