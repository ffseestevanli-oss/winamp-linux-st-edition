#pragma once

#include <QAbstractItemView>
#include <QScroller>
#include <QScrollerProperties>

// Lists in the phone layout scroll when they are dragged. It follows the mouse
// button, since that also covers touch: Qt turns a finger into mouse events when
// nothing else takes it, and some desktops on phones never send anything else.
inline void setFingerScroll(QAbstractItemView *view, bool on) {
    QWidget *area = view->viewport();
    if (!on) {
        QScroller::ungrabGesture(area);
        return;
    }
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    QScroller::grabGesture(area, QScroller::LeftMouseButtonGesture);
    QScroller *scroller = QScroller::scroller(area);
    QScrollerProperties how = scroller->scrollerProperties();
    for (const auto metric : {QScrollerProperties::HorizontalOvershootPolicy, QScrollerProperties::VerticalOvershootPolicy})
        how.setScrollMetric(metric, QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    scroller->setScrollerProperties(how);
}
