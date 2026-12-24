// skin_color.h — the accent color of skins that let you choose one
#pragma once

#include <QColor>
#include <QDialog>
#include <QImage>
#include <QVector>
#include <functional>

class QLineEdit;

// One color, or several that run along the skin from left to right.
//
// Artwork that takes the accent is drawn in greys and pure red. A pixel with
// the channels (r, g, g) stands for the grey g plus r - g parts of the accent,
// so greys stay as they are and smooth edges stay smooth.
class SkinAccent {
public:
    struct Choice {
        QString id, name;
    };
    // The first solid is the color Steventechno Sober starts with. It has no pastel.
    static const QVector<Choice> &solids();   // "steventechno", then "red", "Red" ...
    static const QVector<Choice> &pastels();  // "pastel-red", "Red" ...
    static const QVector<Choice> &blends();   // "rainbow", "pastel-rainbow"

    // The id of a choice, or "#rrggbb". Anything else gives an invalid accent.
    static SkinAccent fromId(const QString &id);

    bool isValid() const { return !m_stops.isEmpty(); }
    // The color at a place from 0 (left) to 1 (right).
    QColor at(double place) const;
    // "accent <place> <share> <r,g,b[,a]>": the share of the accent, from 0 to 1,
    // mixed into the given grey. The place and what follows can be left out.
    QColor parse(const QString &value) const;
    // Colors the artwork. "x" runs the accent across the picture, a number
    // takes the color at that place.
    void tint(QImage &image, const QString &place) const;
    // A small round sample for menus, with a tick if it is the current choice.
    QPixmap sample(int size, qreal scale, bool chosen = false) const;

    // Dark colors are lifted until they can be told from the dark skin.
    static QColor readable(const QColor &color);

private:
    QVector<QColor> m_stops;
};

// Hue along the bottom, saturation and brightness in the square above it.
class ColorMap : public QWidget {
    Q_OBJECT
public:
    explicit ColorMap(QWidget *parent = nullptr);
    void setColor(const QColor &color);
    QColor color() const { return QColor::fromHsvF(float(m_hue), float(m_saturation), float(m_value)); }
    QSize sizeHint() const override { return {272, 216}; }

signals:
    void picked(const QColor &color);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QRect square() const;
    QRect strip() const;
    void take(QPoint pos);

    double m_hue = 0, m_saturation = 1, m_value = 1;
    bool m_onStrip = false;
};

// The small "Custom" window. The skin follows while a color is being chosen,
// and Cancel puts the old one back.
class SkinColorDialog : public QDialog {
    Q_OBJECT
public:
    SkinColorDialog(const QString &current, QWidget *parent);

signals:
    void colorChosen(const QString &id);

private:
    void show(const QColor &color, QObject *source);

    ColorMap *m_map;
    QLineEdit *m_hex;
    QWidget *m_sample;
    QColor m_color;
};
