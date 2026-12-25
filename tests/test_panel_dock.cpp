#include <QtTest>
#include <QSettings>
#include <QTemporaryDir>
#include <QWidget>
#include "../src/panel_dock.h"

bool g_snapWindowsEnabled = true;
int g_snapDistance = 25;

using namespace PanelLayout;

// main, equalizer below it, playlist to the right, library under both.
class TestPanelDock : public QObject {
    Q_OBJECT

    struct Player {
        QWidget main, eq, playlist, library;
        PanelDock *dock;

        Player() {
            for (QWidget *w : {&main, &eq, &playlist, &library})
                w->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
            main.setFixedSize(275, 116);
            eq.setFixedSize(275, 116);
            playlist.setFixedSize(275, 232);
            library.setFixedSize(550, 100);
            dock = new PanelDock(&main);
            dock->addPanel(&eq, "Equalizer");
            dock->addPanel(&playlist, "Playlist");
            dock->addPanel(&library, "Library");
            dock->place(&main, QPoint(50, 50));
            dock->place(&eq, QPoint(50, 166));
            dock->place(&playlist, QPoint(325, 50));
            dock->place(&library, QPoint(50, 282));
        }
        ~Player() { delete dock; }
        void show() {
            for (QWidget *w : {&main, &eq, &playlist, &library})
                w->show();
            QTest::qWait(750);   // a window manager may still place a panel that just opened
        }
        QList<QPoint> positions() const { return {main.pos(), eq.pos(), playlist.pos(), library.pos()}; }
        QList<QPoint> shifted(QPoint by) const {
            QList<QPoint> out = positions();
            for (QPoint &p : out)
                p += by;
            return out;
        }
        // The pointer comes back to the panel once the window manager lets go.
        void letGo(QWidget *w) {
            QEvent enter(QEvent::Enter);
            QCoreApplication::sendEvent(w, &enter);
        }
    };

private slots:
    void init() {
        g_snapWindowsEnabled = true;
        g_snapDistance = 25;
    }

    void touchingNeedsFlushEdges() {
        const QRect a(0, 0, 100, 50);
        QVERIFY(touching(a, QRect(100, 0, 10, 10)));
        QVERIFY(touching(a, QRect(-20, 50, 100, 10)));
        QVERIFY(touching(a, QRect(100, 50, 10, 10)));   // corner
        QVERIFY(!touching(a, QRect(101, 0, 10, 10)));
        QVERIFY(!touching(a, QRect(100, 51, 10, 10)));
        QVERIFY(!touching(a, QRect(50, 10, 10, 10)));   // overlap
        QVERIFY(!touching(a, QRect()));
    }

    void snapsToEdgesAndLinesUp() {
        const QVector<QRect> fixed{QRect(100, 100, 275, 116)};
        // Below, a little off to the side.
        QCOMPARE(snapOffset({QRect(110, 226, 275, 116)}, fixed, 25), QPoint(-10, -10));
        // Below, further along: joined, but kept where it is sideways.
        QCOMPARE(snapOffset({QRect(180, 226, 275, 116)}, fixed, 25), QPoint(0, -10));
        // Right, with the bottom edges level.
        QCOMPARE(snapOffset({QRect(380, 0, 275, 220)}, fixed, 25), QPoint(-5, -4));
        // Left and above.
        QCOMPARE(snapOffset({QRect(-180, 100, 275, 116)}, fixed, 25), QPoint(5, 0));
        QCOMPARE(snapOffset({QRect(100, -20, 275, 116)}, fixed, 25), QPoint(0, 4));
        // Out of reach.
        QCOMPARE(snapOffset({QRect(100, 242, 275, 116)}, fixed, 25), QPoint());
        QCOMPARE(snapOffset({QRect(500, 100, 275, 116)}, fixed, 25), QPoint());
    }

    void snapsIntoTheCornerOfTwoPanels() {
        const QVector<QRect> fixed{QRect(0, 0, 275, 116), QRect(275, 0, 275, 232)};
        QCOMPARE(snapOffset({QRect(8, 125, 260, 90)}, fixed, 25), QPoint(7, -9));
    }

    void snapsToTheScreen() {
        const QVector<QRect> screen{QRect(0, 0, 1600, 956)};
        QCOMPARE(snapOffset({QRect(12, 400, 275, 116)}, {}, 25, screen), QPoint(-12, 0));
        QCOMPARE(snapOffset({QRect(1330, 850, 275, 116)}, {}, 25, screen), QPoint(-5, -10));
        // The outer edge of a group counts, not the edges inside it.
        QCOMPARE(snapOffset({QRect(20, 400, 275, 116), QRect(-255, 400, 275, 116)}, {}, 25, screen), QPoint());
        QCOMPARE(snapOffset({QRect(600, 600, 275, 116), QRect(600, 716, 275, 232)}, {}, 25, screen), QPoint(0, 8));
        QCOMPARE(snapOffset({QRect(600, 400, 275, 116)}, {}, 25, screen), QPoint());
    }

    void draggedGroupSnapsToTheScreen() {
        const QRect area = QGuiApplication::primaryScreen()->availableGeometry();
        Player p;
        p.show();
        QVERIFY(p.dock->beginDrag(&p.main, QPoint(60, 60)));
        p.dock->dragTo(QPoint(60, 60) - QPoint(50, 50) + area.topLeft() + QPoint(15, 12));
        QCOMPARE(p.main.pos(), area.topLeft());
        QCOMPARE(p.library.pos(), area.topLeft() + QPoint(0, 232));
        g_snapWindowsEnabled = false;
        p.dock->dragTo(QPoint(10, 10) + area.topLeft() + QPoint(15, 12));
        QCOMPARE(p.main.pos(), area.topLeft() + QPoint(15, 12));
        p.dock->endDrag();
    }

    void resizedEdgesLineUp() {
        const QVector<QRect> fixed{QRect(0, 0, 275, 232)};
        const QSize least(200, 100);
        const Qt::Edges corner = Qt::RightEdge | Qt::BottomEdge;
        QCOMPARE(snapEdges(QRect(275, 0, 620, 215), corner, fixed, 25, least), QRect(275, 0, 620, 232));
        QCOMPARE(snapEdges(QRect(275, 0, 620, 250), corner, fixed, 25, least), QRect(275, 0, 620, 232));
        QCOMPARE(snapEdges(QRect(275, 0, 620, 258), corner, fixed, 25, least), QRect(275, 0, 620, 258));
        QCOMPARE(snapEdges(QRect(275, 0, 620, 215), Qt::RightEdge, fixed, 25, least), QRect(275, 0, 620, 215));
        QCOMPARE(snapEdges(QRect(285, 12, 610, 300), Qt::LeftEdge | Qt::TopEdge, fixed, 25, least),
                 QRect(275, 0, 620, 312));
        QCOMPARE(snapEdges(QRect(275, 0, 620, 245), corner, fixed, 25, QSize(200, 240)), QRect(275, 0, 620, 245));
    }

    void resizingIgnoresPanelsItPushes() {
        Player p;
        p.show();
        // The equalizer rests on the playlist's left, the library below it: pulling
        // the bottom down takes the library along but still sees the equalizer.
        const QRect wanted(p.playlist.pos(), QSize(275, 240));
        QCOMPARE(p.dock->snapResize(&p.playlist, wanted, Qt::BottomEdge).height(), 232);
        const QRect wide(p.library.pos(), QSize(540, 100));
        QCOMPARE(p.dock->snapResize(&p.library, wide, Qt::RightEdge).width(), 550);
    }

    void shadingPullsUpWhatIsBelow() {
        const QVector<QRect> before{QRect(0, 0, 275, 116), QRect(0, 116, 275, 116), QRect(0, 232, 275, 200)};
        const auto after = resized(before, 0, QSize(275, 14));
        QCOMPARE(after[1], QRect(0, 14, 275, 116));
        QCOMPARE(after[2], QRect(0, 130, 275, 200));
        QCOMPARE(resized(after, 0, QSize(275, 116)), before);
    }

    void shadingLeavesAPanelHeldByAnother() {
        // The library also rests against the taller playlist.
        const QVector<QRect> before{QRect(0, 0, 275, 116), QRect(0, 116, 275, 116),
                                    QRect(275, 0, 275, 232), QRect(0, 232, 550, 200)};
        const auto after = resized(before, 1, QSize(275, 14));
        QCOMPARE(after[3], before[3]);
        QCOMPARE(resized(after, 1, QSize(275, 116)), before);
    }

    void doubleSizeKeepsTheStackTogether() {
        const QVector<QRect> before{QRect(0, 0, 275, 116), QRect(0, 116, 275, 116),
                                    QRect(275, 0, 275, 232), QRect(0, 232, 550, 200)};
        const auto after = resized(before, 0, QSize(550, 232));
        QCOMPARE(after[1].topLeft(), QPoint(0, 232));
        QCOMPARE(after[2].topLeft(), QPoint(550, 0));
        QCOMPARE(after[3].topLeft(), QPoint(0, 348));
        QCOMPARE(resized(after, 0, QSize(275, 116)), before);
    }

    // A move the dock did not make stands for one by the window manager.
    void outsideMoveOfAnyPanelMovesAll() {
        Player p;
        p.show();
        QWidget *const each[] = {&p.main, &p.eq, &p.playlist, &p.library};
        for (QWidget *w : each) {
            const auto wanted = p.shifted(QPoint(30, 20));
            w->move(w->pos() + QPoint(17, 3));
            w->move(w->pos() + QPoint(13, 17));
            p.letGo(w);
            QCOMPARE(p.positions(), wanted);
        }
    }

    void outsideMoveLeavesLoosePanelsAndSnapsWhenLetGo() {
        Player p;
        p.dock->place(&p.library, QPoint(50, 500));
        p.show();
        p.eq.move(p.eq.pos() + QPoint(5, 200));
        QCOMPARE(p.library.pos(), QPoint(50, 500));
        QCOMPARE(p.main.pos(), QPoint(55, 250));   // not snapped while it is held
        p.letGo(&p.eq);
        // The stack's bottom edge, 482, was within reach of the library.
        QCOMPARE(p.main.pos(), QPoint(50, 268));
        QCOMPARE(p.library.pos(), QPoint(50, 500));
        QVERIFY(p.dock->isAttached(&p.library));
    }

    void titlebarDragTakesOnePanelOut() {
        Player p;
        p.show();
        QVERIFY(p.dock->beginDrag(&p.library, QPoint(60, 290)));
        p.dock->dragTo(QPoint(70, 300));
        QCOMPARE(p.library.pos(), QPoint(50, 282));   // still within reach
        p.dock->dragTo(QPoint(60, 390));
        p.dock->endDrag();
        QCOMPARE(p.library.pos(), QPoint(50, 382));
        QCOMPARE(p.main.pos(), QPoint(50, 50));
        QVERIFY(!p.dock->isAttached(&p.library));
        QVERIFY(p.dock->beginDrag(&p.main, QPoint(60, 60)));
        p.dock->dragTo(QPoint(160, 60));
        p.dock->endDrag();
        QCOMPARE(p.positions(), (QList<QPoint>{{150, 50}, {150, 166}, {425, 50}, {50, 382}}));
    }

    void closedPanelReopensAttached() {
        Player p;
        p.show();
        p.library.hide();
        p.main.move(150, 80);
        p.letGo(&p.main);
        p.library.show();
        QCOMPARE(p.library.pos(), QPoint(150, 312));
        QVERIFY(p.dock->isAttached(&p.library));
    }

    void nothingFollowsWithSnappingOff() {
        g_snapWindowsEnabled = false;
        Player p;
        p.show();
        p.main.move(80, 90);
        p.letGo(&p.main);
        QCOMPARE(p.positions(), (QList<QPoint>{{80, 90}, {50, 166}, {325, 50}, {50, 282}}));
    }

    void noRoomBelowMovesTheGroupUp() {
        Player p;
        const QRect room = p.main.screen()->availableGeometry();
        QVERIFY(room.width() < 1100);   // no room beside the group either
        const int top = room.y() + room.height() - 300;
        p.library.setMinimumSize(480, 240);
        p.library.setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        p.library.resize(620, 400);
        p.dock->place(&p.main, QPoint(200, top));
        p.dock->place(&p.eq, QPoint(200, top + 116));
        p.dock->place(&p.playlist, QPoint(475, top));
        p.main.show();
        p.eq.show();
        p.playlist.show();
        p.dock->placeByStack(&p.library);
        p.library.show();
        QVERIFY(room.contains(p.library.geometry()));
        QVERIFY(!p.library.geometry().intersects(p.main.geometry() | p.eq.geometry() | p.playlist.geometry()));
        QVERIFY(p.dock->isAttached(&p.library));
        QCOMPARE(p.eq.pos() - p.main.pos(), QPoint(0, 116));
        QCOMPARE(p.library.height(), 240);
    }

    void arrangementIsSaved() {
        QTemporaryDir dir;
        QSettings s(dir.filePath("a.conf"), QSettings::IniFormat);
        {
            Player p;
            p.dock->place(&p.playlist, QPoint(50, 382));   // under the library
            p.show();
            p.main.hide();   // as when quitting from the tray
            p.dock->saveSettings(s);
        }
        Player p;
        p.dock->loadSettings(s);
        p.dock->place(&p.main, QPoint(100, 60));
        p.main.show();
        p.playlist.show();   // before the panels that connect it
        p.library.show();
        p.eq.show();
        QCOMPARE(p.positions(), (QList<QPoint>{{100, 60}, {100, 176}, {100, 392}, {100, 292}}));
        QVERIFY(p.dock->isAttached(&p.playlist));
    }
};

QTEST_MAIN(TestPanelDock)
#include "test_panel_dock.moc"
