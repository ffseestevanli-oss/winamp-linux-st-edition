#include "skin_color.h"
#include "app_theme.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QTimer>
#include <QToolButton>
#include <cmath>

namespace {
struct Named {
    const char *id, *name;
    QRgb color;
};
constexpr Named kColors[] = {
    {"red", "Red", 0xffff4953},       {"orange", "Orange", 0xffff9622},
    {"yellow", "Yellow", 0xffffd041}, {"lime", "Lime", 0xffa7ef45},
    {"green", "Green", 0xff3bdd7d},   {"teal", "Teal", 0xff2bd4bd},
    {"cyan", "Cyan", 0xff30cdee},     {"blue", "Blue", 0xff5797ff},
    {"indigo", "Indigo", 0xff8474ff}, {"purple", "Purple", 0xffb45cf6},
    {"magenta", "Magenta", 0xffff4fd8}, {"pink", "Pink", 0xffff6fa3},
};
constexpr Named kOriginal = {"steventechno", "Steventechno Blue", 0xff29a5d7};
constexpr QRgb kRainbow[] = {0xffff4953, 0xffff9622, 0xffffd041, 0xff63f97f, 0xff3bf69d,
                             0xff30cdee, 0xff5797ff, 0xff8464ff, 0xffcc55e9, 0xffff4fd8};

QColor mix(const QColor &a, const QColor &b, double share) {
    const auto part = [share](int x, int y) { return qBound(0, int(std::lround(x + (y - x) * share)), 255); };
    return QColor(part(a.red(), b.red()), part(a.green(), b.green()), part(a.blue(), b.blue()));
}

QColor pastel(const QColor &color) { return mix(color, Qt::white, .52); }

double luminance(const QColor &color) {
    const auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) + .0722 * linear(color.blueF());
}
} // namespace

const QVector<SkinAccent::Choice> &SkinAccent::solids() {
    static const auto list = [] {
        QVector<Choice> out = {{QString::fromLatin1(kOriginal.id), QString::fromLatin1(kOriginal.name)}};
        for (const auto &c : kColors) out.append({QString::fromLatin1(c.id), QString::fromLatin1(c.name)});
        return out;
    }();
    return list;
}

const QVector<SkinAccent::Choice> &SkinAccent::pastels() {
    static const auto list = [] {
        QVector<Choice> out;
        for (const auto &c : kColors)
            out.append({QStringLiteral("pastel-") + QLatin1String(c.id), QString::fromLatin1(c.name)});
        return out;
    }();
    return list;
}

const QVector<SkinAccent::Choice> &SkinAccent::blends() {
    static const QVector<Choice> list = {{QStringLiteral("rainbow"), QStringLiteral("Rainbow")},
                                         {QStringLiteral("pastel-rainbow"), QStringLiteral("Pastel rainbow")}};
    return list;
}

QColor SkinAccent::readable(const QColor &color) {
    QColor out = color.toRgb();
    for (int i = 0; i < 40 && luminance(out) < .24; ++i) out = mix(out, Qt::white, .05);
    return out;
}

SkinAccent SkinAccent::fromId(const QString &id) {
    SkinAccent accent;
    const bool soft = id.startsWith(QLatin1String("pastel-"));
    const QString name = soft ? id.mid(7) : id;
    if (id == QLatin1String(kOriginal.id)) {
        accent.m_stops.append(QColor(kOriginal.color));
    } else if (name == QLatin1String("rainbow")) {
        for (const QRgb c : kRainbow) accent.m_stops.append(QColor(c));
    } else if (!soft && id.size() == 7 && id.startsWith('#') && QColor(id).isValid()) {
        accent.m_stops.append(QColor(id));
    } else {
        for (const auto &c : kColors)
            if (name == QLatin1String(c.id)) accent.m_stops.append(QColor(c.color));
    }
    for (QColor &c : accent.m_stops) c = readable(soft ? pastel(c) : c);
    return accent;
}

QColor SkinAccent::at(double place) const {
    if (m_stops.isEmpty()) return Qt::gray;
    const double t = qBound(0., place, 1.) * (m_stops.size() - 1);
    const int i = qMin(int(t), int(m_stops.size()) - 1);
    return i + 1 < m_stops.size() ? mix(m_stops[i], m_stops[i + 1], t - i) : m_stops[i];
}

QColor SkinAccent::parse(const QString &value) const {
    const QStringList parts = value.split(' ', Qt::SkipEmptyParts);
    if (parts.value(0) != QLatin1String("accent")) return QColor();
    const QColor color = at(parts.value(1, QStringLiteral("0.5")).toDouble());
    if (parts.size() < 4) return color;
    const QStringList base = parts[3].split(',');
    if (base.size() < 3) return QColor();
    QColor out = mix(QColor(base[0].toInt(), base[1].toInt(), base[2].toInt()), color, parts[2].toDouble());
    if (base.size() > 3) out.setAlpha(qBound(0, base[3].toInt(), 255));
    return out;
}

void SkinAccent::tint(QImage &image, const QString &place) const {
    image = image.convertToFormat(QImage::Format_ARGB32);
    const bool across = place == QLatin1String("x");
    QVector<QColor> colors;
    for (int x = 0; x < (across ? image.width() : 1); ++x)
        colors.append(at(across ? x / double(qMax(1, image.width() - 1)) : place.toDouble()));
    for (int y = 0; y < image.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int grey = qGreen(line[x]), share = qRed(line[x]) - grey;
            if (share <= 0) continue;
            const QColor &c = colors[across ? x : 0];
            const auto part = [&](int channel) { return qMin(255, grey + (channel * share + 127) / 255); };
            line[x] = qRgba(part(c.red()), part(c.green()), part(c.blue()), qAlpha(line[x]));
        }
    }
}

QPixmap SkinAccent::sample(int size, qreal scale, bool chosen) const {
    QPixmap out(qRound(size * scale), qRound(size * scale));
    out.setDevicePixelRatio(scale);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient run(0, 0, size, 0);
    for (int i = 0; i <= 10; ++i) run.setColorAt(i / 10., at(i / 10.));
    p.setBrush(run);
    p.setPen(QPen(QColor(0, 0, 0, 90), 1));
    p.drawEllipse(QRectF(1, 1, size - 2, size - 2));
    if (chosen) {
        p.setPen(QPen(QColor(18, 18, 18), size / 8., Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF({{size * .29, size * .52}, {size * .44, size * .67}, {size * .71, size * .36}}));
    }
    return out;
}

// ---- Color map ----

ColorMap::ColorMap(QWidget *parent) : QWidget(parent) {
    setMinimumSize(220, 170);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::CrossCursor);
    setAccessibleName(QStringLiteral("Color map"));
}

QRect ColorMap::square() const { return rect().adjusted(6, 6, -6, -32); }
QRect ColorMap::strip() const { return QRect(6, height() - 20, width() - 12, 14); }

void ColorMap::setColor(const QColor &color) {
    const QColor hsv = color.toHsv();
    // Greys have no hue and black no saturation, so keep the last ones.
    if (hsv.hsvHueF() >= 0) m_hue = hsv.hsvHueF();
    if (hsv.valueF() > 0) m_saturation = hsv.hsvSaturationF();
    m_value = hsv.valueF();
    update();
}

void ColorMap::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRect box = square(), bar = strip();
    QPainterPath shape;
    shape.addRoundedRect(box, 4, 4);
    p.save();
    p.setClipPath(shape);
    QLinearGradient across(box.topLeft(), box.topRight());
    across.setColorAt(0, Qt::white);
    across.setColorAt(1, QColor::fromHsvF(float(m_hue), 1, 1));
    p.fillRect(box, across);
    QLinearGradient down(box.topLeft(), box.bottomLeft());
    down.setColorAt(0, QColor(0, 0, 0, 0));
    down.setColorAt(1, Qt::black);
    p.fillRect(box, down);
    p.restore();

    QLinearGradient hues(bar.topLeft(), bar.topRight());
    for (int i = 0; i <= 6; ++i) hues.setColorAt(i / 6., QColor::fromHsvF(float(i % 6) / 6, 1, 1));
    p.setPen(Qt::NoPen);
    p.setBrush(hues);
    p.drawRoundedRect(bar, 7, 7);

    const auto handle = [&p](QPointF at, double radius, const QColor &fill) {
        p.setBrush(fill);
        p.setPen(QPen(QColor(0, 0, 0, 150), 4));
        p.drawEllipse(at, radius, radius);
        p.setPen(QPen(Qt::white, 2));
        p.drawEllipse(at, radius, radius);
    };
    handle({box.left() + m_saturation * box.width(), box.top() + (1 - m_value) * box.height()}, 7, color());
    handle({bar.left() + m_hue * bar.width(), bar.top() + bar.height() / 2.}, 8,
           QColor::fromHsvF(float(m_hue), 1, 1));
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(palette().highlight(), 1));
        p.drawRoundedRect(QRectF(m_onStrip ? bar : box).adjusted(-3, -3, 3, 3), 6, 6);
    }
}

void ColorMap::take(QPoint pos) {
    const QRect box = square(), bar = strip();
    if (m_onStrip) {
        // The far end is red again. Stop just before it so the handle stays there.
        m_hue = qBound(0., (pos.x() - bar.left()) / double(bar.width()), .999);
    } else {
        m_saturation = qBound(0., (pos.x() - box.left()) / double(box.width()), 1.);
        m_value = 1 - qBound(0., (pos.y() - box.top()) / double(box.height()), 1.);
    }
    update();
    emit picked(color());
}

void ColorMap::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) return;
    m_onStrip = event->pos().y() > square().bottom() + 6;
    take(event->pos());
}

void ColorMap::mouseMoveEvent(QMouseEvent *event) {
    if (event->buttons() & Qt::LeftButton) take(event->pos());
}

void ColorMap::keyPressEvent(QKeyEvent *event) {
    const double step = event->modifiers() & Qt::ShiftModifier ? .1 : .01;
    const int x = (event->key() == Qt::Key_Right) - (event->key() == Qt::Key_Left);
    const int y = (event->key() == Qt::Key_Up) - (event->key() == Qt::Key_Down);
    if (event->key() == Qt::Key_Space) {
        m_onStrip = !m_onStrip; // arrows move the other handle
        update();
        return;
    }
    if (!x && !y) {
        QWidget::keyPressEvent(event);
        return;
    }
    if (m_onStrip) {
        m_hue = qBound(0., m_hue + (x + y) * step, .999);
    } else {
        m_saturation = qBound(0., m_saturation + x * step, 1.);
        m_value = qBound(0., m_value + y * step, 1.);
    }
    update();
    emit picked(color());
}

// ---- Custom color window ----

SkinColorDialog::SkinColorDialog(const QString &current, QWidget *parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Skin color"));
    auto *layout = new QVBoxLayout(this);
    layout->setSpacing(10);

    auto *swatches = new QGridLayout;
    swatches->setSpacing(4);
    const auto addSwatch = [&](const QString &id, const QString &name, int row, int column, int rows = 1) {
        const QColor color = SkinAccent::fromId(id).at(0);
        auto *swatch = new QToolButton(this);
        swatch->setFixedSize(22, 22 * rows + swatches->spacing() * (rows - 1));
        swatch->setToolTip(name);
        swatch->setAccessibleName(name);
        swatch->setStyleSheet(QString("QToolButton {background:%1; border:1px solid rgba(0,0,0,90); border-radius:4px;}"
                                      "QToolButton:hover, QToolButton:focus {border:2px solid palette(highlight);}")
                                  .arg(color.name()));
        connect(swatch, &QToolButton::clicked, this, [this, color] { show(color, nullptr); });
        swatches->addWidget(swatch, row, column, rows, 1);
    };
    const auto &solids = SkinAccent::solids(), &pastels = SkinAccent::pastels();
    for (int i = 0; i < solids.size(); ++i) addSwatch(solids[i].id, solids[i].name, 0, i, i ? 1 : 2);
    for (int i = 0; i < pastels.size(); ++i)
        addSwatch(pastels[i].id, "Pastel " + pastels[i].name.toLower(), 1, i + 1);
    layout->addLayout(swatches);

    m_map = new ColorMap(this);
    layout->addWidget(m_map, 1);

    auto *row = new QHBoxLayout;
    m_sample = new QWidget(this);
    m_sample->setFixedSize(44, 26);
    m_hex = new QLineEdit(this);
    m_hex->setMaximumWidth(90);
    m_hex->setAccessibleName(QStringLiteral("Color code"));
    m_hex->setValidator(new QRegularExpressionValidator(QRegularExpression("#?[0-9A-Fa-f]{6}"), m_hex));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    for (auto *button : buttons->buttons()) button->setIcon(QIcon());
    row->addWidget(m_sample);
    row->addWidget(m_hex);
    row->addStretch();
    row->addWidget(buttons);
    layout->addLayout(row);

    // Dragging sends many colors. The skin follows about 30 times a second.
    auto *follow = new QTimer(this);
    follow->setSingleShot(true);
    follow->setInterval(33);
    const auto announce = [this] { emit colorChosen(m_color.name()); };
    connect(follow, &QTimer::timeout, this, announce);
    show(SkinAccent::fromId(current).at(.5), nullptr);

    const auto changed = [follow] { if (!follow->isActive()) follow->start(); };
    connect(m_map, &ColorMap::picked, this, [this, changed](const QColor &color) { show(color, m_map); changed(); });
    connect(m_hex, &QLineEdit::textEdited, this, [this, changed](const QString &text) {
        const QColor color(text.startsWith('#') ? text : '#' + text);
        if (!m_hex->hasAcceptableInput() || !color.isValid()) return;
        show(color, m_hex);
        changed();
    });
    for (auto *swatch : findChildren<QToolButton *>()) connect(swatch, &QToolButton::clicked, this, changed);
    connect(buttons, &QDialogButtonBox::accepted, this, [this, follow, announce] {
        follow->stop();
        announce();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(this, &QDialog::rejected, this, [this, follow, current] {
        follow->stop();
        emit colorChosen(current);
    });
    waApplyTheme(this);
    layout->setSizeConstraint(QLayout::SetFixedSize);
}

void SkinColorDialog::show(const QColor &color, QObject *source) {
    m_color = color;
    if (source != m_map) m_map->setColor(color);
    if (source != m_hex) m_hex->setText(color.name());
    m_sample->setStyleSheet(QString("background:%1; border:1px solid rgba(0,0,0,90); border-radius:4px;")
                                .arg(color.name()));
}
