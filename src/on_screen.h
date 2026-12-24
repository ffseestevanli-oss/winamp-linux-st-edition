#pragma once

#include <QWidget>
#include <QWindow>

// Whether anybody can see this widget. Its window may be hidden, minimized, or
// not shown by the desktop at the moment, as on another workspace.
inline bool isOnScreen(const QWidget *widget) {
    if (!widget || !widget->isVisible() || widget->window()->isMinimized()) return false;
    const QWindow *window = widget->window()->windowHandle();
    return window && window->isExposed();
}
