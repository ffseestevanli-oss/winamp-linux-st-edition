// window_blur.h — asks the desktop to blur what is behind a window
#pragma once

#include <QObject>
#include <QPointer>
#include <QRegion>
#include <QWidget>
#include <memory>

// The desktop draws the blur, so it only works where the desktop offers it:
//  - X11: KWin with its Blur effect, through _KDE_NET_WM_BLUR_BEHIND_REGION.
//  - Wayland: ext-background-effect-v1 (Plasma 6.7+, GNOME 51+, Hyprland, niri,
//    COSMIC) or KDE's older blur protocol (Plasma 5 and 6 before 6.7).
// The window itself must be translucent.
class WindowBlur : public QObject {
    Q_OBJECT
public:
    explicit WindowBlur(QWidget *window);
    ~WindowBlur() override;

    // The desktop can blur behind windows right now.
    bool available() const { return m_available; }
    // The part of the window to blur, in window coordinates. Empty turns it off.
    void setRegion(const QRegion &region);

signals:
    void availableChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Backend;
    struct X11Backend;
    struct WaylandBackend;

    void refresh();
    void apply();

    QWidget *m_window;
    QPointer<QObject> m_handle; // the QWindow that is being watched
    QRegion m_region;
    bool m_available = false;
    std::unique_ptr<Backend> m_backend;
};
