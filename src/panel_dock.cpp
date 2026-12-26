#include "panel_dock.h"
#include "compat.h"
#include "constants.h"

#include <QEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>
#include <QStyleHints>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include <cmath>
#include <cstdlib>
#include <cstring>
#if defined(HAVE_XCB) && QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
#include <xcb/xcb.h>
#define WA_DOCK_XCB 1
#endif

namespace {
// QRect::right() and bottom() are inclusive; these are the first pixel outside.
int endX(const QRect &r) { return r.x() + r.width(); }
int endY(const QRect &r) { return r.y() + r.height(); }

constexpr int kSettleMs = 700;
constexpr int kReportMs = 1000;
constexpr int kTileMs = 500;
constexpr int kResizeReports = 3;

#if defined(WA_DOCK_XCB)
xcb_atom_t internAtom(xcb_connection_t *conn, const char *name) {
    auto *reply = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, uint16_t(std::strlen(name)), name), nullptr);
    const xcb_atom_t value = reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
    std::free(reply);
    return value;
}
#endif

// KDE lists every window that does not ask to be left out, also those that belong
// to another one. Called before each show, because hiding a window clears its state.
void skipTaskbar(QWidget *widget) {
#if defined(WA_DOCK_XCB)
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !x11->connection() || !widget->windowHandle())
        return;
    xcb_connection_t *conn = x11->connection();
    static const xcb_atom_t state = internAtom(conn, "_NET_WM_STATE");
    static const xcb_atom_t skip = internAtom(conn, "_NET_WM_STATE_SKIP_TASKBAR");
    xcb_change_property(conn, XCB_PROP_MODE_APPEND, xcb_window_t(widget->winId()), state, XCB_ATOM_ATOM, 32, 1, &skip);
#else
    Q_UNUSED(widget);
#endif
}

// KWin keeps a window on the screen when the window itself asks to move, which
// would pull an attached panel over its neighbours at the screen edge. A move
// request marked as coming from the user is followed exactly.
bool askManagerToMove(QWidget *widget, const QPoint &pos, bool onScreenToo = false) {
#if defined(WA_DOCK_XCB)
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    const QScreen *screen = widget->screen();
    if (!x11 || !x11->connection() || !screen || !widget->isVisible() || !widget->windowHandle()
        || (!onScreenToo && screen->availableVirtualGeometry().contains(QRect(pos, widget->size()))))
        return false;
    xcb_connection_t *conn = x11->connection();
    static const xcb_atom_t atom = internAtom(conn, "_NET_MOVERESIZE_WINDOW");
    if (atom == XCB_ATOM_NONE)
        return false;
    // Qt scales positions from the screen's own corner.
    const QPoint origin = screen->geometry().topLeft();
    const qreal scale = widget->devicePixelRatioF();
    xcb_client_message_event_t event = {};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = xcb_window_t(widget->winId());
    event.type = atom;
    event.data.data32[0] = XCB_GRAVITY_NORTH_WEST | (1u << 8) | (1u << 9) | (2u << 12);
    event.data.data32[1] = uint32_t(int32_t(origin.x() + std::lround((pos.x() - origin.x()) * scale)));
    event.data.data32[2] = uint32_t(int32_t(origin.y() + std::lround((pos.y() - origin.y()) * scale)));
    const xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    xcb_send_event(conn, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   reinterpret_cast<const char *>(&event));
    xcb_flush(conn);
    return true;
#else
    Q_UNUSED(widget);
    Q_UNUSED(pos);
    Q_UNUSED(onScreenToo);
    return false;
#endif
}

// The part of a screen inside the desktop's work area. Qt leaves out taskbars
// when there is more than one screen, so that its available area is all of it.
QRect withoutTaskbars(const QScreen *screen) {
    const QRect whole = screen->geometry();
#if defined(WA_DOCK_XCB)
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !x11->connection())
        return whole;
    xcb_connection_t *conn = x11->connection();
    static const xcb_atom_t atom = internAtom(conn, "_NET_WORKAREA");
    const xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    auto *reply = xcb_get_property_reply(conn, xcb_get_property(conn, 0, root, atom, XCB_ATOM_CARDINAL, 0, 4), nullptr);
    QRect area;
    if (reply && reply->format == 32 && xcb_get_property_value_length(reply) >= 16) {
        const auto *v = static_cast<const uint32_t *>(xcb_get_property_value(reply));
        const qreal scale = screen->devicePixelRatio();
        const QPoint origin = whole.topLeft();
        area = QRect(QPoint(origin.x() + std::lround((int32_t(v[0]) - origin.x()) / scale),
                            origin.y() + std::lround((int32_t(v[1]) - origin.y()) / scale)),
                     QSize(std::lround(v[2] / scale), std::lround(v[3] / scale)));
    }
    std::free(reply);
    if (area.intersects(whole))
        return area & whole;
#endif
    return whole;
}

// What to snap to on the screen that `rect` is mostly on.
QVector<QRect> screenAreas(const QRect &rect, const QWidget *widget) {
    const QScreen *screen = QGuiApplication::screenAt(rect.center());
    if (!screen)
        screen = widget->screen();
    if (!screen)
        return {};
    QVector<QRect> areas{screen->availableGeometry()};
    if (QGuiApplication::screens().size() > 1)
        areas.append(withoutTaskbars(screen));
    return areas;
}
}

namespace PanelLayout {

bool touching(const QRect &a, const QRect &b) {
    if (a.isEmpty() || b.isEmpty())
        return false;
    const bool meetX = endX(a) == b.x() || endX(b) == a.x();
    const bool meetY = endY(a) == b.y() || endY(b) == a.y();
    const bool shareX = a.x() <= endX(b) && b.x() <= endX(a);
    const bool shareY = a.y() <= endY(b) && b.y() <= endY(a);
    return (meetX && shareY) || (meetY && shareX);
}

QVector<int> connected(const QVector<QRect> &rects, int start) {
    QVector<int> found{start};
    for (int i = 0; i < found.size(); ++i) {
        for (int other = 0; other < rects.size(); ++other) {
            if (!found.contains(other) && touching(rects[found[i]], rects[other]))
                found.append(other);
        }
    }
    return found;
}

QPoint snapOffset(const QVector<QRect> &moving, const QVector<QRect> &fixed, int distance,
                  const QVector<QRect> &screens) {
    int bestX = distance + 1;
    int bestY = distance + 1;
    const auto consider = [](int &best, int offset) {
        if (std::abs(offset) < std::abs(best))
            best = offset;
    };
    for (const QRect &m : moving) {
        for (const QRect &f : fixed) {
            if (m.isEmpty() || f.isEmpty())
                continue;
            const int toRight = endX(f) - m.x();
            const int toLeft = f.x() - endX(m);
            const int toBottom = endY(f) - m.y();
            const int toTop = f.y() - endY(m);
            const bool nearX = toRight >= -distance && toLeft <= distance;
            const bool nearY = toBottom >= -distance && toTop <= distance;
            if (!nearX || !nearY)
                continue;
            consider(bestX, toRight);
            consider(bestX, toLeft);
            consider(bestY, toBottom);
            consider(bestY, toTop);
            // Line up edges only along a side that is being joined.
            if (std::abs(toBottom) <= distance || std::abs(toTop) <= distance) {
                consider(bestX, f.x() - m.x());
                consider(bestX, endX(f) - endX(m));
            }
            if (std::abs(toRight) <= distance || std::abs(toLeft) <= distance) {
                consider(bestY, f.y() - m.y());
                consider(bestY, endY(f) - endY(m));
            }
        }
    }
    QRect whole;
    for (const QRect &m : moving)
        whole |= m;
    for (const QRect &s : screens) {
        consider(bestX, s.x() - whole.x());
        consider(bestX, endX(s) - endX(whole));
        consider(bestY, s.y() - whole.y());
        consider(bestY, endY(s) - endY(whole));
    }
    return QPoint(std::abs(bestX) <= distance ? bestX : 0, std::abs(bestY) <= distance ? bestY : 0);
}

QRect snapEdges(const QRect &rect, Qt::Edges edges, const QVector<QRect> &fixed, int distance,
                const QSize &minimum) {
    const auto nearest = [distance](int edge, const QVector<int> &lines, int low, int high) {
        int best = distance + 1;
        for (int line : lines) {
            if (line >= low && line <= high && std::abs(line - edge) < std::abs(best))
                best = line - edge;
        }
        return std::abs(best) <= distance ? edge + best : edge;
    };
    QVector<int> linesX;
    QVector<int> linesY;
    for (const QRect &f : fixed) {
        if (f.isEmpty())
            continue;
        linesX << f.x() << endX(f);
        linesY << f.y() << endY(f);
    }
    constexpr int far = 1 << 24;
    int left = rect.x(), top = rect.y(), right = endX(rect), bottom = endY(rect);
    if (edges & Qt::LeftEdge)
        left = nearest(left, linesX, -far, right - minimum.width());
    if (edges & Qt::RightEdge)
        right = nearest(right, linesX, left + minimum.width(), far);
    if (edges & Qt::TopEdge)
        top = nearest(top, linesY, -far, bottom - minimum.height());
    if (edges & Qt::BottomEdge)
        bottom = nearest(bottom, linesY, top + minimum.height(), far);
    return QRect(left, top, right - left, bottom - top);
}

QVector<QRect> resized(const QVector<QRect> &rects, int changed, const QSize &size) {
    const QRect before = rects[changed];
    const int dx = size.width() - before.width();
    const int dy = size.height() - before.height();
    QVector<QRect> out = rects;
    out[changed].setSize(size);

    QVector<int> order;
    QHash<int, QPoint> shift;
    for (int i = 0; i < rects.size(); ++i) {
        if (i == changed || !touching(before, rects[i]))
            continue;
        if (rects[i].y() == endY(before))
            shift[i] = QPoint(0, dy);
        else if (rects[i].x() == endX(before))
            shift[i] = QPoint(dx, 0);
        else
            shift[i] = QPoint();
        order.append(i);
    }
    for (int i = 0; i < order.size(); ++i) {
        for (int other = 0; other < rects.size(); ++other) {
            if (other != changed && !shift.contains(other) && touching(rects[order[i]], rects[other])) {
                shift[other] = shift[order[i]];
                order.append(other);
            }
        }
    }
    for (int i : order)
        out[i].translate(shift[i]);

    // A panel that also rests against one that stays put must not slide under it.
    for (int pass = 0; pass < order.size(); ++pass) {
        bool changedAny = false;
        for (int i : order) {
            if (out[i] == rects[i])
                continue;
            for (int other = 0; other < rects.size(); ++other) {
                if (other != i && other != changed && out[i].intersects(out[other])
                    && !rects[i].intersects(rects[other]) && out[other] == rects[other]) {
                    out[i] = rects[i];
                    changedAny = true;
                    break;
                }
            }
        }
        if (!changedAny)
            break;
    }
    return out;
}

}  // namespace PanelLayout

PanelDock::PanelDock(QWidget *main) : QObject(main) {
    addPanel(main, QStringLiteral("Main"));
}

void PanelDock::addPanel(QWidget *widget, const QString &name) {
    Panel panel;
    panel.widget = widget;
    panel.name = name;
    panel.rect = widget->geometry();
    panel.seen = widget->pos();
    panels.append(panel);
    widget->installEventFilter(this);
}

int PanelDock::indexOf(const QObject *widget) const {
    for (int i = 0; i < panels.size(); ++i) {
        if (panels[i].widget == widget)
            return i;
    }
    return -1;
}

// Panels shown inside the main window, by a skin such as Bento, are not windows.
bool PanelDock::active(int index) const {
    const QWidget *w = panels[index].widget;
    return w->isVisible() && w->isWindow()
        && !(w->windowState() & (Qt::WindowFullScreen | Qt::WindowMaximized));
}

QVector<QRect> PanelDock::rects() const {
    QVector<QRect> out;
    for (int i = 0; i < panels.size(); ++i)
        out.append(active(i) ? panels[i].rect : QRect());
    return out;
}

// Closed panels count at the place they will reopen in, so that the order in
// which a stack is reopened does not matter.
QVector<QRect> PanelDock::rectsWithClosed() const {
    QVector<QRect> out = rects();
    for (int i = 1; i < panels.size(); ++i) {
        if (panels[i].hasOffset && !panels[i].widget->isVisible())
            out[i] = QRect(panels[0].rect.topLeft() + panels[i].offset, panels[i].rect.size());
    }
    return out;
}

QVector<int> PanelDock::attachedTo(int index) const {
    if (!g_snapWindowsEnabled)
        return {index};
    return PanelLayout::connected(rects(), index);
}

bool PanelDock::isAttached(const QWidget *widget) const {
    const int index = indexOf(widget);
    return index > 0 && active(index) && attachedTo(0).contains(index);
}

void PanelDock::moveTo(int index, const QPoint &pos) {
    Panel &panel = panels[index];
    panel.rect.moveTopLeft(pos);
    if (panel.widget->pos() == pos)
        return;
    if (panel.lastRequest.isValid() && panel.lastRequest.elapsed() > kReportMs)
        panel.requested.clear();
    panel.requested.append(pos);
    panel.lastRequest.start();
    panel.widget->move(pos);
    askManagerToMove(panel.widget, pos);
}

void PanelDock::place(QWidget *widget, const QPoint &pos) {
    const int index = indexOf(widget);
    if (index < 0 || !waCanPositionWindows())
        return;
    panels[index].rect.setSize(widget->size());
    const QPoint shift = pos - panels[index].rect.topLeft();
    const QVector<int> followers = index == 0 ? attachedTo(0) : QVector<int>{index};
    for (int i : followers)
        moveTo(i, panels[i].rect.topLeft() + shift);
}

bool PanelDock::hasPlace(const QWidget *widget) const {
    const int index = indexOf(widget);
    return index >= 0 && (panels[index].hasOffset || panels[index].opened);
}

QRect PanelDock::snappedSize(int index, const QRect &wanted, Qt::Edges edges) const {
    if (!g_snapWindowsEnabled)
        return wanted;
    const QVector<QRect> all = rects();
    const QVector<int> attached = attachedTo(index);
    // Panels resting on the moving edge are pushed along, so they are no guide.
    const QSize probe = all[index].size() + QSize(edges & Qt::RightEdge ? 1 : 0, edges & Qt::BottomEdge ? 1 : 0);
    const QVector<QRect> after = PanelLayout::resized(all, index, probe);
    const QRect reach = wanted.adjusted(-g_snapDistance, -g_snapDistance, g_snapDistance, g_snapDistance);
    QVector<QRect> fixed;
    for (int i = 0; i < all.size(); ++i) {
        if (i != index && after[i] == all[i] && (attached.contains(i) || reach.intersects(all[i])))
            fixed.append(all[i]);
    }
    fixed += screenAreas(wanted, panels[index].widget);
    return PanelLayout::snapEdges(wanted, edges, fixed, g_snapDistance, panels[index].widget->minimumSize());
}

QRect PanelDock::snapResize(QWidget *widget, const QRect &wanted, Qt::Edges edges) {
    const int index = indexOf(widget);
    if (index < 0 || !active(index) || !waCanPositionWindows())
        return wanted;
    panels[index].ownResize.start();
    return snappedSize(index, wanted, edges);
}

void PanelDock::placeByStack(QWidget *widget) {
    const int index = indexOf(widget);
    if (index < 0 || !waCanPositionWindows())
        return;
    QRect stack = panels[0].rect;
    const QVector<int> attached = attachedTo(0);
    for (int i : attached)
        stack |= panels[i].rect;
    const QScreen *screen = panels[0].widget->screen();
    const QRect room = screen ? screen->availableGeometry() : stack;
    // Further left when it is too wide, but still under the group.
    const QPoint below(qMax(room.x(), qMin(stack.x(), endX(room) - widget->width())), endY(stack));
    for (const QPoint &spot : {below, QPoint(endX(stack), stack.y()),
                               QPoint(stack.x() - widget->width(), stack.y()),
                               QPoint(stack.x(), stack.y() - widget->height())}) {
        if (room.contains(QRect(spot, widget->size()))) {
            place(widget, spot);
            return;
        }
    }
    const int least = widget->minimumHeight();
    if (stack.height() + least > room.height())
        return;
    const int height = qBound(least, endY(room) - below.y(), qMax(least, widget->height()));
    const int up = qMax(0, below.y() + height - endY(room));
    if (up > 0) {
        dropGroup();
        for (int i : attached)
            moveTo(i, panels[i].rect.topLeft() - QPoint(0, up));
    }
    widget->resize(widget->width(), height);
    place(widget, below - QPoint(0, up));
}

void PanelDock::startGroup(int index, const QVector<int> &members) {
    leader = index;
    carrier = -1;
    group = members;
    groupOffsets.clear();
    groupStart.clear();
    for (int i : group) {
        groupStart[i] = panels[i].rect.topLeft();
        groupOffsets[i] = panels[i].rect.topLeft() - panels[leader].rect.topLeft();
    }
}

void PanelDock::snapGroup(const QVector<int> &members, const QPoint &leaderPos, bool toScreen) {
    QPoint pos = leaderPos;
    if (g_snapWindowsEnabled) {
        QVector<QRect> moving;
        QVector<QRect> fixed;
        for (int i = 0; i < panels.size(); ++i) {
            if (members.contains(i))
                moving.append(QRect(leaderPos + groupOffsets[i], panels[i].rect.size()));
            else if (active(i))
                fixed.append(panels[i].rect);
        }
        QVector<QRect> screens;
        if (toScreen) {
            QRect whole;
            for (const QRect &rect : moving)
                whole |= rect;
            screens = screenAreas(whole, panels[0].widget);
        }
        pos += PanelLayout::snapOffset(moving, fixed, g_snapDistance, screens);
    }
    for (int i : members)
        moveTo(i, pos + groupOffsets[i]);
}

bool PanelDock::beginDrag(QWidget *widget, const QPoint &globalPos) {
    if (waSystemMove(widget))
        return false;
    const int index = indexOf(widget);
    if (index < 0)
        return false;
    endOutsideMove();
    startGroup(index, index == 0 ? attachedTo(0) : QVector<int>{index});
    grab = globalPos - panels[index].rect.topLeft();
    pressed = globalPos;
    const QWidget *main = panels[0].widget;
    canHandOver = index == 0 && main->minimumSize() != main->maximumSize();
    return true;
}

void PanelDock::dragTo(const QPoint &globalPos) {
    if (leader < 0 || outsideMove)
        return;
    if (canHandOver) {
        // Not before the pointer moves, so that clicks and double clicks still work.
        if ((globalPos - pressed).manhattanLength() < QGuiApplication::styleHints()->startDragDistance())
            return;
        canHandOver = false;
        // The manager keeps the window as far from the pointer as it finds it, so
        // first catch up. Not with move(): Qt would then report the pointer wrongly.
        if (!panels[0].widget->isMaximized())
            askManagerToMove(panels[0].widget, globalPos - grab, true);
        if (handToManager())
            return;
    }
    snapGroup(group, globalPos - grab);
}

bool PanelDock::handToManager() {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    QWindow *window = panels[0].widget->windowHandle();
    if (window && window->startSystemMove()) {
        leader = -1;
        return true;
    }
#endif
    return false;
}

void PanelDock::endDrag() {
    if (!outsideMove)
        leader = -1;
}

bool PanelDock::eventFilter(QObject *watched, QEvent *event) {
    // While the window manager moves or resizes a panel it holds the pointer, so
    // the pointer coming back means that the panel was let go. The native window
    // gets these events even when the pointer is over a child, like the song list.
    if (watched->isWindowType() || event->type() == QEvent::Enter) {
        if (event->type() == QEvent::Enter || event->type() == QEvent::MouseMove
            || event->type() == QEvent::MouseButtonPress) {
            endOutsideMove();
            endOutsideResize();
        }
        return false;
    }
    const int index = indexOf(watched);
    if (index < 0 || !waCanPositionWindows())
        return false;
    switch (event->type()) {
    case QEvent::Move:
        panelMoved(index);
        break;
    case QEvent::Resize:
        panelResized(index);
        break;
    case QEvent::Show:
        if (index > 0 && panels[index].widget->isWindow())
            skipTaskbar(panels[index].widget);
        panelShown(index);
        break;
    case QEvent::Hide:
        panelHidden(index);
        break;
    default:
        break;
    }
    return false;
}

void PanelDock::panelShown(int index) {
    Panel &panel = panels[index];
    if (!panel.widget->isWindow())
        return;
    panel.rect = panel.widget->geometry();
    panel.seen = panel.widget->pos();
    if (QWindow *window = panel.widget->windowHandle())
        window->installEventFilter(this);  // a panel can get a new one between shows
    panel.settling = true;
    panel.opened = true;
    if (outsideMove)
        dropGroup();
    panel.shown.start();
    if (index == 0 || !panel.hasOffset)
        return;
    // The main window may have moved while this panel was closed.
    panel.hasOffset = false;
    const QPoint back = panels[0].rect.topLeft() + panel.offset;
    QVector<QRect> all = rectsWithClosed();
    all[index].moveTopLeft(back);
    if (PanelLayout::connected(all, 0).contains(index))
        moveTo(index, back);
}

void PanelDock::panelHidden(int index) {
    Panel &panel = panels[index];
    if (outsideMove || leader == index)
        dropGroup();
    if (!panel.widget->isWindow() || !g_snapWindowsEnabled)
        return;
    if (index == 0) {
        rememberPlaces();
    } else if (active(0) && !panel.hasOffset) {
        rememberOffsets({index});
    }
}

void PanelDock::rememberPlaces() {
    QVector<int> open;
    for (int i = 1; i < panels.size(); ++i) {
        if (active(i))
            open.append(i);
    }
    rememberOffsets(open);
    // Only for panels that close now. One that stays open can still be moved.
    QTimer::singleShot(0, this, [this] {
        for (int i = 1; i < panels.size(); ++i) {
            if (active(i))
                panels[i].hasOffset = false;
        }
    });
}

void PanelDock::rememberOffsets(const QVector<int> &closing) {
    if (!g_snapWindowsEnabled)
        return;
    QVector<QRect> all = rects();
    all[0] = panels[0].rect;
    for (int i : closing)
        all[i] = panels[i].rect;
    const QVector<int> attached = PanelLayout::connected(all, 0);
    for (int i : closing) {
        panels[i].hasOffset = attached.contains(i);
        panels[i].offset = panels[i].rect.topLeft() - panels[0].rect.topLeft();
    }
}

void PanelDock::panelMoved(int index) {
    Panel &panel = panels[index];
    const QPoint pos = panel.widget->pos();
    panel.seen = pos;
    if (!panel.widget->isWindow() || pos == panel.rect.topLeft())
        return;
    if (!active(index)) {
        if (!panel.widget->isVisible())
            panel.rect.moveTopLeft(pos);
        return;
    }
    // Resized from its left or top edge: the panels around it stay.
    if (panel.widget->size() != panel.rect.size()) {
        panel.rect.moveTopLeft(pos);
        return;
    }
    // A late report of a move we asked for, already replaced by a newer one.
    if (panel.lastRequest.isValid() && panel.lastRequest.elapsed() < kReportMs && panel.requested.contains(pos))
        return;
    // The window manager chose its own place for a panel that just opened.
    if (index != 0 && panel.settling && panel.shown.elapsed() < kSettleMs) {
        panel.settling = false;
        moveTo(index, panel.rect.topLeft());
        return;
    }
    if (leader >= 0 && leader != index)
        return;
    if (leader < 0) {
        startGroup(index, attachedTo(index));
        outsideMove = true;
    }
    if (!outsideMove)
        return;
    panel.rect.moveTopLeft(pos);
    for (int i : group) {
        if (i != index)
            moveTo(i, pos + groupOffsets[i]);
    }
}

void PanelDock::dropGroup() {
    if (outsideMove) {
        carrier = leader;
        carried.start();
    }
    outsideMove = false;
    leader = -1;
}

void PanelDock::endOutsideMove() {
    if (!outsideMove)
        return;
    const int moved = leader;
    dropGroup();
    // The window manager has already snapped a window that moves alone.
    if (active(moved))
        snapGroup(group, panels[moved].rect.topLeft(), group.size() > 1);
}

// Super+right-drag on KDE. A single report is a tiling or a maximize, which
// keeps the size the window manager chose.
void PanelDock::endOutsideResize() {
    const int index = resizing;
    resizing = -1;
    if (index <= 0 || resizeReports < kResizeReports || !active(index))
        return;
    Panel &panel = panels[index];
    const QRect now = panel.rect;
    Qt::Edges edges;
    edges.setFlag(Qt::LeftEdge, now.x() != resizeStart.x());
    edges.setFlag(Qt::TopEdge, now.y() != resizeStart.y());
    edges.setFlag(Qt::RightEdge, endX(now) != endX(resizeStart));
    edges.setFlag(Qt::BottomEdge, endY(now) != endY(resizeStart));
    const QRect snapped = snapResize(panel.widget, now, edges);
    if (snapped != now)
        panel.widget->setGeometry(snapped);
}

void PanelDock::panelResized(int index) {
    Panel &panel = panels[index];
    const QSize size = panel.widget->size();
    if (!panel.widget->isWindow() || size == panel.rect.size())
        return;
    if (!active(index)) {
        if (!panel.widget->isVisible())
            panel.rect.setSize(size);
        return;
    }
    // The window manager gave the panel a new position with its new size, as when
    // KDE tiles a window dragged to the screen edge. That is no group move: the
    // panels it was carrying go back. The matching Move event comes after this one.
    const QWindow *window = panel.widget->windowHandle();
    const bool reported = window && window->size() == size
        && !(panel.ownResize.isValid() && panel.ownResize.elapsed() < kReportMs);
    if (reported) {
        if (resizing != index) {
            resizing = index;
            resizeReports = 0;
            resizeStart = panel.rect;
        }
        ++resizeReports;
    }
    if (window && window->size() == size && window->position() != panel.rect.topLeft()) {
        // The tiling can come just after the pointer was released.
        dropGroup();
        panel.rect = QRect(window->position(), size);
        if (carrier == index && carried.elapsed() < kTileMs) {
            carrier = -1;
            for (int i : group) {
                if (i != index)
                    moveTo(i, groupStart[i]);
            }
        }
        return;
    }
    if (outsideMove)
        dropGroup();
    const QVector<QRect> before = rects();
    panel.rect.setSize(size);
    if (!g_snapWindowsEnabled)
        return;
    const QVector<QRect> after = PanelLayout::resized(before, index, size);
    for (int i = 0; i < after.size(); ++i) {
        if (i != index && after[i] != before[i])
            moveTo(i, after[i].topLeft());
    }
}

void PanelDock::saveSettings(QSettings &s) const {
    s.beginGroup("Panels");
    for (int i = 1; i < panels.size(); ++i) {
        const Panel &panel = panels[i];
        if (isAttached(panel.widget))
            s.setValue(panel.name, panel.rect.topLeft() - panels[0].rect.topLeft());
        else if (panel.hasOffset && !(active(0) && active(i)))
            s.setValue(panel.name, panel.offset);
        else
            s.remove(panel.name);
        // One that stands on its own is kept by its place on the screen.
        const QString loose = QStringLiteral("Loose") + panel.name;
        if (panel.opened && !s.contains(panel.name))
            s.setValue(loose, panel.rect.topLeft());
        else
            s.remove(loose);
    }
    s.endGroup();
}

void PanelDock::loadSettings(QSettings &s) {
    s.beginGroup("Panels");
    for (int i = 1; i < panels.size(); ++i) {
        panels[i].hasOffset = s.contains(panels[i].name);
        panels[i].offset = s.value(panels[i].name).toPoint();
        const QString loose = QStringLiteral("Loose") + panels[i].name;
        if (s.contains(loose) && QGuiApplication::screenAt(s.value(loose).toPoint())) {
            place(panels[i].widget, s.value(loose).toPoint());
            panels[i].opened = true;
        }
    }
    s.endGroup();
}
