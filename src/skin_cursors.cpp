#include "skin_cursors.h"

#include <QDir>
#include <QEvent>
#include <QFile>
#include <QPixmap>
#include <algorithm>

namespace {

constexpr int kMaxSide = 256;
constexpr int kMaxFrames = 256;
constexpr qint64 kMaxFileBytes = 8 * 1024 * 1024;

quint32 number(const QByteArray &d, qsizetype at, int bytes) {
    quint32 out = 0;
    if (at < 0 || at + bytes > d.size()) return 0;
    for (int i = 0; i < bytes; ++i)
        out |= quint32(quint8(d[at + i])) << (8 * i);
    return out;
}

// Windows can invert the screen under a cursor, which X11 and Wayland cannot.
// Such pixels become black with a white outline, so they show on any background.
void outlineInverted(QImage &image, const QVector<QPoint> &inverted) {
    for (const QPoint &p : inverted)
        image.setPixel(p, qRgb(0, 0, 0));
    for (const QPoint &p : inverted) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const QPoint q = p + QPoint(dx, dy);
                if (image.rect().contains(q) && qAlpha(image.pixel(q)) == 0)
                    image.setPixel(q, qRgb(255, 255, 255));
            }
        }
    }
}

// The picture inside a cursor: a bitmap without its file header, with the colors
// on top of a 1-bit transparency mask, or a whole PNG.
QImage decodePicture(const QByteArray &d) {
    if (d.startsWith("\x89PNG")) {
        // Check the size before the pixels are unpacked.
        const auto side = [&d](int at) {
            return (number(d, at, 1) << 24) | (number(d, at + 1, 1) << 16)
                 | (number(d, at + 2, 1) << 8) | number(d, at + 3, 1);
        };
        if (side(16) == 0 || side(16) > kMaxSide || side(20) == 0 || side(20) > kMaxSide) return {};
        return QImage::fromData(d, "PNG").convertToFormat(QImage::Format_ARGB32);
    }

    const quint32 header = number(d, 0, 4);
    const quint32 w = number(d, 4, 4);
    const quint32 h = number(d, 8, 4) / 2;
    const quint32 bpp = number(d, 14, 2);
    if (header < 40 || header > 124 || w == 0 || w > kMaxSide || h == 0 || h > kMaxSide
        || number(d, 16, 4) != 0
        || (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32))
        return {};
    quint32 colors = 0;
    if (bpp <= 8) {
        colors = number(d, 32, 4);
        if (colors == 0 || colors > (1u << bpp)) colors = 1u << bpp;
    }
    const qsizetype palette = header;
    const qsizetype pixels = palette + colors * 4;
    const qsizetype stride = (w * bpp + 31) / 32 * 4;
    const qsizetype mask = pixels + stride * h;
    const qsizetype maskStride = (w + 31) / 32 * 4;
    if (mask > d.size()) return {};
    const bool hasMask = mask + maskStride * h <= d.size();
    if (!hasMask && bpp != 32) return {};

    bool hasAlpha = false;
    if (bpp == 32) {
        for (qsizetype i = pixels + 3; i < mask && !hasAlpha; i += 4)
            hasAlpha = d[i] != 0;
    }

    QImage out(int(w), int(h), QImage::Format_ARGB32);
    QVector<QPoint> inverted;
    for (quint32 y = 0; y < h; ++y) {
        const qsizetype row = pixels + stride * (h - 1 - y);
        const qsizetype maskRow = mask + maskStride * (h - 1 - y);
        for (quint32 x = 0; x < w; ++x) {
            quint32 rgb;
            if (bpp <= 8) {
                const int shift = 8 - bpp - (x * bpp) % 8;
                const quint32 index = (quint8(d[row + x * bpp / 8]) >> shift) & ((1u << bpp) - 1);
                rgb = index < colors ? number(d, palette + index * 4, 3) : 0;
            } else {
                rgb = number(d, row + x * bpp / 8, 3);
            }
            QRgb pixel = 0xff000000u | rgb;
            if (hasAlpha) {
                pixel = (number(d, row + x * 4 + 3, 1) << 24) | rgb;
            } else if (hasMask && (quint8(d[maskRow + x / 8]) >> (7 - x % 8)) & 1) {
                pixel = 0;
                if (rgb) inverted.append(QPoint(int(x), int(y)));
            }
            out.setPixel(int(x), int(y), pixel);
        }
    }
    outlineInverted(out, inverted);
    return out;
}

// A .cur or .ico file, which can hold the same picture in several sizes.
CursorFrame decodeStill(const QByteArray &d) {
    const quint32 type = number(d, 2, 2);
    const quint32 count = number(d, 4, 2);
    if (number(d, 0, 2) != 0 || (type != 1 && type != 2) || count > 64) return {};

    // Windows shows cursors at 32x32, so take the size closest to that.
    CursorFrame best;
    for (quint32 i = 0; i < count; ++i) {
        const qsizetype entry = 6 + i * 16;
        const quint32 size = number(d, entry + 8, 4);
        const quint32 offset = number(d, entry + 12, 4);
        if (entry + 16 > d.size() || offset >= quint64(d.size())) continue;
        CursorFrame frame;
        frame.image = decodePicture(d.mid(offset, qMin<qint64>(size, d.size() - offset)));
        if (frame.image.isNull()) continue;
        if (type == 2) {
            frame.hotspot = QPoint(qMin<int>(number(d, entry + 4, 2), frame.image.width() - 1),
                                   qMin<int>(number(d, entry + 6, 2), frame.image.height() - 1));
        }
        if (best.image.isNull()
            || qAbs(frame.image.width() - 32) < qAbs(best.image.width() - 32))
            best = frame;
    }
    return best;
}

QVector<CursorFrame> decodeAnimated(const QByteArray &d) {
    QVector<CursorFrame> pictures;
    QVector<quint32> rates, sequence;
    quint32 defaultRate = 0;

    // Chunks sit side by side, except that the pictures are inside a LIST.
    qsizetype at = 12;
    while (at + 8 <= d.size()) {
        const QByteArray id = d.mid(at, 4);
        const qsizetype body = at + 8;
        const qsizetype size = qMin<qint64>(number(d, at + 4, 4), d.size() - body);
        if (id == "LIST") {
            at = body + 4;
            continue;
        }
        if (id == "anih") {
            defaultRate = number(d, body + 28, 4);
        } else if (id == "rate" || id == "seq ") {
            QVector<quint32> &list = id == "rate" ? rates : sequence;
            for (qsizetype i = 0; i + 4 <= size && list.size() < kMaxFrames; i += 4)
                list.append(number(d, body + i, 4));
        } else if (id == "icon" && pictures.size() < kMaxFrames) {
            pictures.append(decodeStill(d.mid(body, size)));
        }
        at = body + size + (size & 1);
    }

    QVector<CursorFrame> out;
    const qsizetype steps = sequence.isEmpty() ? pictures.size() : sequence.size();
    for (qsizetype i = 0; i < steps; ++i) {
        const quint32 picture = sequence.isEmpty() ? quint32(i) : sequence[i];
        if (picture >= quint32(pictures.size()) || pictures[picture].image.isNull()) continue;
        CursorFrame frame = pictures[picture];
        // Counted in sixtieths of a second.
        const quint32 rate = i < rates.size() ? rates[i] : defaultRate;
        frame.msecs = int(qBound<quint32>(1, rate, 3600) * 1000 / 60);
        out.append(frame);
    }
    return out;
}

bool isBlank(const QImage &image) {
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y))) return false;
        }
    }
    return true;
}

// The area around each area, whose cursor is used when a skin has none for it.
const QHash<QByteArray, QByteArray> &surroundings() {
    static const QHash<QByteArray, QByteArray> map = {
        {"TITLEBAR", "NORMAL"}, {"CLOSE", "TITLEBAR"}, {"MIN", "TITLEBAR"},
        {"WINBUT", "TITLEBAR"}, {"MAINMENU", "TITLEBAR"}, {"SONGNAME", "NORMAL"},
        {"VOLBAL", "NORMAL"}, {"POSBAR", "NORMAL"},
        {"WSNORMAL", "TITLEBAR"}, {"MMENU", "MAINMENU"}, {"WSPOSBAR", "WSNORMAL"},
        {"EQNORMAL", "NORMAL"}, {"EQTITLE", "EQNORMAL"}, {"EQCLOSE", "EQTITLE"},
        {"EQSLID", "EQNORMAL"},
        {"PNORMAL", "NORMAL"}, {"PTBAR", "PNORMAL"}, {"PCLOSE", "PTBAR"},
        {"PWINBUT", "PTBAR"}, {"PVSCROLL", "PNORMAL"}, {"PWSNORM", "PTBAR"},
        {"NORMAL", {}},
        // Without a file of its own, the desktop's resize cursor says more.
        {"PSIZE", {}},
    };
    return map;
}

} // namespace

QVector<CursorFrame> decodeCursorFile(const QByteArray &data) {
    if (data.startsWith("RIFF") && data.mid(8, 4) == "ACON") return decodeAnimated(data);
    const CursorFrame still = decodeStill(data);
    return still.image.isNull() ? QVector<CursorFrame>() : QVector<CursorFrame>{still};
}

SkinCursors &SkinCursors::instance() {
    // Never destroyed: cursors must not outlive or outrun the application object.
    static SkinCursors *self = new SkinCursors;
    return *self;
}

SkinCursors::SkinCursors() {
    m_clock.start();
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &SkinCursors::animate);
}

void SkinCursors::load(const QString &skinDir) {
    m_cursors.clear();
    const QFileInfoList files = skinDir.isEmpty()
        ? QFileInfoList() : QDir(skinDir).entryInfoList({"*.cur", "*.ani"}, QDir::Files, QDir::Name);
    for (const QFileInfo &info : files) {
        const QByteArray name = info.completeBaseName().toUpper().toLatin1();
        if (!surroundings().contains(name) || m_cursors.contains(name) || info.size() > kMaxFileBytes)
            continue;
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly)) continue;
        const QVector<CursorFrame> frames = decodeCursorFile(file.readAll());
        // An empty picture would make the pointer vanish, so it counts as missing.
        if (std::all_of(frames.begin(), frames.end(), [](const CursorFrame &f) { return isBlank(f.image); }))
            continue;
        Animation cursor;
        for (const CursorFrame &frame : frames) {
            cursor.frames.append(QCursor(QPixmap::fromImage(frame.image), frame.hotspot.x(), frame.hotspot.y()));
            cursor.msecs.append(frame.msecs);
            cursor.total += frame.msecs;
        }
        m_cursors.insert(name, cursor);
    }

    for (Use &use : m_uses) {
        use.file = fileFor(use.area);
        use.frame = -1;
        apply(use);
    }
    animate();
}

QByteArray SkinCursors::fileFor(QByteArray area) const {
    while (!area.isEmpty() && !m_cursors.contains(area))
        area = surroundings().value(area);
    return area;
}

void SkinCursors::set(QWidget *widget, const char *area, Qt::CursorShape shape) {
    m_uses.erase(std::remove_if(m_uses.begin(), m_uses.end(),
                                [](const Use &use) { return use.widget.isNull(); }), m_uses.end());
    auto use = std::find_if(m_uses.begin(), m_uses.end(),
                            [widget](const Use &u) { return u.widget == widget; });
    if (use == m_uses.end()) {
        widget->installEventFilter(this);
        m_uses.append(Use{widget, {}, shape, {}, -1});
        use = m_uses.end() - 1;
    } else if (use->area == area && use->shape == shape) {
        return;
    }
    use->area = area;
    use->shape = shape;
    use->file = fileFor(area);
    use->frame = -1;
    apply(*use);
    animate();
}

void SkinCursors::apply(Use &use) {
    if (!use.widget) return;
    const auto cursor = m_cursors.constFind(use.file);
    if (cursor == m_cursors.constEnd()) {
        use.widget->setCursor(use.shape);
        return;
    }
    const int frame = frameNow(*cursor, nullptr);
    if (frame == use.frame) return;
    use.frame = frame;
    use.widget->setCursor(cursor->frames[frame]);
}

int SkinCursors::frameNow(const Animation &cursor, int *untilNext) const {
    if (cursor.frames.size() < 2) return 0;
    int left = int(m_clock.elapsed() % cursor.total);
    int frame = 0;
    while (left >= cursor.msecs[frame])
        left -= cursor.msecs[frame++];
    if (untilNext) *untilNext = cursor.msecs[frame] - left;
    return frame;
}

// Moves the animations on, and sleeps when none of them is under the pointer.
void SkinCursors::animate() {
    int wait = -1;
    for (Use &use : m_uses) {
        const auto cursor = m_cursors.constFind(use.file);
        if (!use.widget || !use.widget->underMouse() || cursor == m_cursors.constEnd()
            || cursor->frames.size() < 2)
            continue;
        apply(use);
        int untilNext = 0;
        frameNow(*cursor, &untilNext);
        wait = wait < 0 ? untilNext : qMin(wait, untilNext);
    }
    if (wait < 0) m_timer.stop();
    else m_timer.start(qMax(wait, 1));
}

bool SkinCursors::eventFilter(QObject *watched, QEvent *event) {
    // The widget counts as under the pointer only after this event.
    if (event->type() == QEvent::Enter)
        QTimer::singleShot(0, this, &SkinCursors::animate);
    return QObject::eventFilter(watched, event);
}
