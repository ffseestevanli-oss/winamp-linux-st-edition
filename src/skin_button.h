// skin_button.h — a push button drawn from the classic skin
#pragma once

#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <qdrawutil.h>
#include "app_theme.h"

// genex.bmp holds a raised and a pressed button. Skins from before Winamp 2.9
// have none, and get a bevel in their own colors.
struct SkinButtonLook {
    QPixmap raised, pressed;
    QColor text;
    QColor face;  // for the bevel, and to fade the text

    bool isValid() const { return face.isValid(); }

    static SkinButtonLook fromClassicSkin(const AppTheme &theme) {
        constexpr int w = 47, h = 15;
        SkinButtonLook look;
        look.face = theme.button;
        look.text = theme.buttonText;
        QImage sheet;
        const QString file = skinFile(WinampBitmaps::instance().basePath, "genex.bmp");
        if (!file.isEmpty()) sheet.load(file);
        if (sheet.width() < w || sheet.height() < 2 * h) return look;
        look.raised = QPixmap::fromImage(sheet.copy(0, 0, w, h));
        look.pressed = QPixmap::fromImage(sheet.copy(0, h, w, h));
        look.face = sheet.pixelColor(w / 2, h / 2);
        look.text = AppTheme::readable(sheet.width() > 54 ? sheet.pixelColor(54, 0) : look.text, look.face);
        return look;
    }
};

class SkinButton : public QPushButton {
public:
    using QPushButton::QPushButton;

    // An invalid look leaves the button to the style sheet.
    void setLook(const SkinButtonLook &look) {
        m_look = look;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override {
        if (!m_look.isValid()) {
            QPushButton::paintEvent(event);
            return;
        }
        QPainter p(this);
        const bool down = isDown() || isChecked();
        if (!m_look.raised.isNull()) {
            qDrawBorderPixmap(&p, rect(), QMargins(4, 4, 4, 4), down ? m_look.pressed : m_look.raised);
        } else {
            const QColor light = AppTheme::mix(m_look.face, Qt::white, 0.4);
            const QColor dark = AppTheme::mix(m_look.face, Qt::black, 0.5);
            p.fillRect(rect(), down ? AppTheme::mix(m_look.face, Qt::black, 0.2) : m_look.face);
            p.setPen(down ? dark : light);
            p.drawLine(0, 0, width() - 1, 0);
            p.drawLine(0, 0, 0, height() - 1);
            p.setPen(down ? light : dark);
            p.drawLine(0, height() - 1, width() - 1, height() - 1);
            p.drawLine(width() - 1, 0, width() - 1, height() - 1);
        }
        p.setPen(isEnabled() ? m_look.text : AppTheme::mix(m_look.text, m_look.face, 0.55));
        p.drawText(rect().translated(down ? 1 : 0, down ? 1 : 0), Qt::AlignCenter | Qt::TextShowMnemonic, text());
    }

private:
    SkinButtonLook m_look;
};
