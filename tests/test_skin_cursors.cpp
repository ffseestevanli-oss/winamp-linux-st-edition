#include <QtTest>
#include <QBuffer>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QWidget>
#include "../src/skin_cursors.h"

namespace {

QByteArray le(quint32 value, int bytes) {
    QByteArray out;
    for (int i = 0; i < bytes; ++i) out.append(char(value >> (8 * i)));
    return out;
}

QByteArray chunk(const char *id, const QByteArray &body) {
    return QByteArray(id, 4) + le(body.size(), 4) + body + QByteArray(body.size() & 1, '\0');
}

// Wraps one picture in a .cur file.
QByteArray cur(const QByteArray &picture, int side, QPoint hotspot) {
    return le(0, 2) + le(2, 2) + le(1, 2) + le(side, 1) + le(side, 1) + le(0, 2)
        + le(hotspot.x(), 2) + le(hotspot.y(), 2) + le(picture.size(), 4) + le(22, 4) + picture;
}

QByteArray header(int side, int bpp) {
    return le(40, 4) + le(side, 4) + le(side * 2, 4) + le(1, 2) + le(bpp, 2) + QByteArray(24, '\0');
}

// A 32x32 cursor of one solid color.
QByteArray solid(QRgb color, QPoint hotspot) {
    QByteArray pixels;
    for (int i = 0; i < 32 * 32; ++i) pixels += le(color, 4);
    return cur(header(32, 32) + pixels + QByteArray(32 * 4, '\0'), 32, hotspot);
}

void write(const QString &path, const QByteArray &data) {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(data);
}

const QRgb red = qRgb(255, 0, 0), green = qRgb(0, 255, 0), blue = qRgb(0, 0, 255);

// Red for 1/10 s, green for 1/5 s, red again for 1/10 s, from two pictures.
QByteArray animated() {
    const QByteArray anih = le(36, 4) + le(2, 4) + le(3, 4) + QByteArray(16, '\0') + le(6, 4) + le(3, 4);
    return chunk("RIFF", "ACON" + chunk("LIST", "INFO" + chunk("INAM", "odd"))
        + chunk("anih", anih) + chunk("rate", le(6, 4) + le(12, 4) + le(6, 4))
        + chunk("seq ", le(0, 4) + le(1, 4) + le(0, 4))
        + chunk("LIST", "fram" + chunk("icon", solid(red, {1, 2})) + chunk("icon", solid(green, {3, 4}))));
}

} // namespace

class TestSkinCursors : public QObject {
    Q_OBJECT
private slots:
    void readsWinampsOwnCursors() {
        const QString assets = QFINDTESTDATA("../assets");
        const QStringList names = QDir(assets).entryList({"*.CUR"});
        QVERIFY(!names.isEmpty());
        for (const QString &name : names) {
            QFile file(assets + "/" + name);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const auto frames = decodeCursorFile(file.readAll());
            QCOMPARE(frames.size(), 1);
            QCOMPARE(frames[0].image.size(), QSize(32, 32));
            QVERIFY(frames[0].image.rect().contains(frames[0].hotspot));
        }
    }

    void readsMonochromeWithInvertedPixels() {
        // 8x8: the first pixel of the top row is white, the second black, the
        // fifth inverts the screen, and the rest is see-through.
        QByteArray color(7 * 4, '\0'), mask;
        for (int i = 0; i < 7; ++i) mask += QByteArray("\xff\0\0\0", 4);
        color += QByteArray("\x88\0\0\0", 4);
        mask += QByteArray("\x3f\0\0\0", 4);
        const auto frames = decodeCursorFile(
            cur(header(8, 1) + le(0, 4) + le(0xffffff, 4) + color + mask, 8, {1, 0}));
        QCOMPARE(frames.size(), 1);
        const QImage &image = frames[0].image;
        QCOMPARE(frames[0].hotspot, QPoint(1, 0));
        QCOMPARE(image.pixel(0, 0), qRgb(255, 255, 255));
        QCOMPARE(image.pixel(1, 0), qRgb(0, 0, 0));
        QCOMPARE(qAlpha(image.pixel(7, 7)), 0);
        QCOMPARE(image.pixel(4, 0), qRgb(0, 0, 0));       // inverted, now black ...
        QCOMPARE(image.pixel(4, 1), qRgb(255, 255, 255)); // ... with a white outline
    }

    void readsPaletteAndPng() {
        // 4 bits per pixel, color 2 of 3 everywhere.
        const QByteArray four = le(40, 4) + le(8, 4) + le(16, 4) + le(1, 2) + le(4, 2)
            + QByteArray(16, '\0') + le(3, 4) + le(0, 4)
            + le(0, 4) + le(0xff, 4) + le(0xff00, 4) + QByteArray(8 * 4, '\x22') + QByteArray(8 * 4, '\0');
        auto frames = decodeCursorFile(cur(four, 8, {0, 0}));
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames[0].image.pixel(5, 5), green);

        QImage image(32, 32, QImage::Format_ARGB32);
        image.fill(blue);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(image.save(&buffer, "PNG"));
        frames = decodeCursorFile(cur(png, 32, {9, 8}));
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames[0].image.pixel(3, 3), blue);
        QCOMPARE(frames[0].hotspot, QPoint(9, 8));
    }

    void readsAnimation() {
        const auto frames = decodeCursorFile(animated());
        QCOMPARE(frames.size(), 3);
        QCOMPARE(frames[0].image.pixel(0, 0), red);
        QCOMPARE(frames[1].image.pixel(0, 0), green);
        QCOMPARE(frames[2].image.pixel(0, 0), red);
        QCOMPARE(frames[1].hotspot, QPoint(3, 4));
        QCOMPARE(frames[0].msecs, 100);
        QCOMPARE(frames[1].msecs, 200);
    }

    void survivesDamagedFiles() {
        QFile asset(QFINDTESTDATA("../assets/MOVE.CUR"));
        QVERIFY(asset.open(QIODevice::ReadOnly));
        QRandomGenerator random(7);
        for (const QByteArray &good : {asset.readAll(), animated(), solid(red, {500, 500})}) {
            for (int size = 0; size < good.size(); size += 1 + good.size() / 300)
                decodeCursorFile(good.left(size));
            for (int round = 0; round < 500; ++round) {
                QByteArray bad = good;
                for (int i = 0; i < 6; ++i)
                    bad[random.bounded(qMin<int>(bad.size(), 200))] = char(random.bounded(256));
                for (const CursorFrame &frame : decodeCursorFile(bad)) {
                    QVERIFY(frame.image.isNull() || frame.image.rect().contains(frame.hotspot));
                    QVERIFY(frame.image.width() <= 256 && frame.image.height() <= 256);
                }
            }
        }
        QVERIFY(decodeCursorFile("not a cursor").isEmpty());
    }

    void usesTheSkinsFiles() {
        QTemporaryDir skin;
        write(skin.filePath("Normal.cur"), solid(red, {1, 1}));
        write(skin.filePath("TITLEBAR.CUR"), solid(green, {2, 2}));
        write(skin.filePath("posbar.cur"), "broken");
        write(skin.filePath("volbal.cur"), cur(header(32, 32) + QByteArray(32 * 32 * 4, '\0')
                                               + QByteArray(32 * 4, '\xff'), 32, {0, 0}));
        SkinCursors &cursors = SkinCursors::instance();
        cursors.load(skin.path());
        QCOMPARE(cursors.fileFor("CLOSE"), QByteArray("TITLEBAR"));
        QCOMPARE(cursors.fileFor("PCLOSE"), QByteArray("NORMAL"));
        QCOMPARE(cursors.fileFor("POSBAR"), QByteArray("NORMAL"));
        QCOMPARE(cursors.fileFor("VOLBAL"), QByteArray("NORMAL"));  // invisible
        QCOMPARE(cursors.fileFor("PSIZE"), QByteArray());

        QWidget w;
        cursors.set(&w, "CLOSE");
        QCOMPARE(w.cursor().hotSpot(), QPoint(2, 2));
        cursors.set(&w, "PSIZE", Qt::SizeFDiagCursor);
        QCOMPARE(w.cursor().shape(), Qt::SizeFDiagCursor);
        cursors.set(&w, "POSBAR");
        QCOMPARE(w.cursor().hotSpot(), QPoint(1, 1));
        cursors.load(QString());   // a skin without cursors
        QCOMPARE(w.cursor().shape(), Qt::ArrowCursor);
    }

    void animatesUnderThePointer() {
        QTemporaryDir skin;
        write(skin.filePath("normal.cur"), animated());
        SkinCursors &cursors = SkinCursors::instance();
        cursors.load(skin.path());
        QWidget w;
        w.resize(100, 100);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        cursors.set(&w, "NORMAL");
        w.setAttribute(Qt::WA_UnderMouse);
        cursors.load(skin.path());
        QSet<int> seen;
        for (int i = 0; i < 50; ++i) {
            seen.insert(w.cursor().hotSpot().x());
            QTest::qWait(20);
        }
        QCOMPARE(seen, QSet<int>({1, 3}));
    }
};

QTEST_MAIN(TestSkinCursors)
#include "test_skin_cursors.moc"
