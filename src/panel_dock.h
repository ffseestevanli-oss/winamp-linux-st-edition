// panel_dock.h: keeps the separate Winamp windows snapped and moving together
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPoint>
#include <QRect>
#include <QVector>

class QSettings;
class QWidget;

// The rules for snapping, on plain rectangles.
namespace PanelLayout {
// Flush edges, or flush corners. Overlapping rectangles do not touch.
bool touching(const QRect &a, const QRect &b);
// Indexes of every rectangle connected to `start`, directly or through others.
QVector<int> connected(const QVector<QRect> &rects, int start);
// How far to shift `moving` so that it sits flush against, or lines up with,
// `fixed`, or so that the outer edges of `moving` meet those of a screen. Null
// when nothing is within `distance`.
QPoint snapOffset(const QVector<QRect> &moving, const QVector<QRect> &fixed, int distance,
                  const QVector<QRect> &screens = {});
// `rect` with the edges being resized brought into line with the nearest edge of
// `fixed` within `distance`. Never smaller than `minimum`.
QRect snapEdges(const QRect &rect, Qt::Edges edges, const QVector<QRect> &fixed, int distance,
                const QSize &minimum);
// Where the rectangles go after rects[changed] is resized to `size`: panels on
// its right and bottom edges stay flush, and bring along what is attached to them.
QVector<QRect> resized(const QVector<QRect> &rects, int changed, const QSize &size);
}

// Panels that touch are attached; there is no other record of it. Dragging the
// main window moves everything attached to it. Dragging another panel by its
// titlebar takes that panel out. A move made by the window manager, such as
// Super+drag, moves everything attached to the panel, whichever panel it is.
//
// Does nothing on native Wayland, where windows cannot be positioned.
class PanelDock : public QObject {
    Q_OBJECT

public:
    explicit PanelDock(QWidget *main);
    void addPanel(QWidget *panel, const QString &name);

    // Titlebar drags. beginDrag is false when the compositor took the drag.
    bool beginDrag(QWidget *panel, const QPoint &globalPos);
    void dragTo(const QPoint &globalPos);
    void endDrag();
    // Has the window manager carry out the drag, with its own snapping, tiling and
    // maximizing at the screen edges. For a main window that can be resized.
    bool handToManager();

    // Moves one panel, or the main window with everything attached to it.
    void place(QWidget *panel, const QPoint &pos);
    // The geometry to use while the user resizes a panel to `wanted` by `edges`.
    QRect snapResize(QWidget *panel, const QRect &wanted, Qt::Edges edges);
    // Flush against everything attached to the main window, on the first side with
    // room: below, right, left, above. Failing that, below and less tall, moving
    // the group up when even that does not fit.
    void placeByStack(QWidget *panel);
    // True when the panel is attached to the main window.
    bool isAttached(const QWidget *panel) const;
    // True when the panel has been open before, now or in the last session.
    bool hasPlace(const QWidget *panel) const;

    // Call before closing several panels at once. Each one keeps its place, even
    // when the panel that connects it to the main window closes first.
    void rememberPlaces();

    void saveSettings(QSettings &s) const;
    void loadSettings(QSettings &s);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Panel {
        QWidget *widget = nullptr;
        QString name;
        QRect rect;          // where it belongs; the window manager can lag behind
        QPoint seen;         // last position reported for it
        QPoint offset;       // from the main window, kept while an attached panel is hidden
        bool hasOffset = false;
        bool opened = false;
        bool settling = false;  // just shown; the window manager may still place it
        QElapsedTimer shown;
        QVector<QPoint> requested;  // moves asked for whose reports may still arrive
        QElapsedTimer lastRequest;
        QElapsedTimer ownResize;    // last resize made through snapResize
    };

    int indexOf(const QObject *widget) const;
    bool active(int index) const;
    QVector<QRect> rects() const;
    QVector<QRect> rectsWithClosed() const;
    QVector<int> attachedTo(int index) const;
    void rememberOffsets(const QVector<int> &closing);
    void moveTo(int index, const QPoint &pos);
    void snapGroup(const QVector<int> &group, const QPoint &leaderPos, bool toScreen = true);
    void panelShown(int index);
    void panelHidden(int index);
    void panelMoved(int index);
    void panelResized(int index);
    void startGroup(int leader, const QVector<int> &members);
    // Finishes a move by the window manager, once the pointer is ours again.
    void endOutsideMove();
    void endOutsideResize();
    QRect snappedSize(int index, const QRect &wanted, Qt::Edges edges) const;
    void dropGroup();

    QVector<Panel> panels;  // the main window is first
    int leader = -1;        // panel being moved, by us or by the window manager
    bool outsideMove = false;
    int resizing = -1;      // panel the window manager is resizing
    int resizeReports = 0;
    QRect resizeStart;
    int carrier = -1;       // panel the window manager moved last, for a moment after
    QElapsedTimer carried;
    QVector<int> group;
    QHash<int, QPoint> groupOffsets;  // from the leader
    QHash<int, QPoint> groupStart;    // positions before the move
    QPoint grab;
    QPoint pressed;     // where the drag began
    bool canHandOver = false;
};
