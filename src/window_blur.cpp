#include "window_blur.h"

#include <QEvent>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>

#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
#include <qguiapplication_platform.h>
#if defined(HAVE_XCB) && QT_CONFIG(xcb)
#include <xcb/xcb.h>
#define BLUR_X11
#endif
#endif

// Qt gives out the wl_surface through winId() from 6.9 on. Older versions need
// Qt's private headers, see WINAMP_QT_PRIVATE in CMakeLists.txt.
#if defined(HAVE_WAYLAND_BLUR)
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0) && QT_CONFIG(wayland)
#define BLUR_WAYLAND
#elif defined(HAVE_QT_PRIVATE)
#include <qpa/qplatformnativeinterface.h>
#define BLUR_WAYLAND
#endif
#endif
#if defined(BLUR_WAYLAND)
#include <wayland-client.h>
#include "ext-background-effect-v1-client-protocol.h"
#include "kde-blur-client-protocol.h"
#endif

struct WindowBlur::Backend {
    virtual ~Backend() = default;
    virtual bool available() = 0;
    virtual void apply(QWindow *window, const QRegion &region) = 0;
    // The native window is going away.
    virtual void release() {}
};

// ---- X11 ----
#if defined(BLUR_X11)
struct WindowBlur::X11Backend : Backend {
    explicit X11Backend(xcb_connection_t *connection) : c(connection) {
        static const char name[] = "_KDE_NET_WM_BLUR_BEHIND_REGION";
        auto *reply = xcb_intern_atom_reply(c, xcb_intern_atom(c, false, sizeof name - 1, name), nullptr);
        if (reply) atom = reply->atom;
        free(reply);
    }

    // KWin puts the property on the root window while its Blur effect runs.
    bool available() override {
        if (!atom) return false;
        const xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
        auto *reply = xcb_list_properties_reply(c, xcb_list_properties(c, root), nullptr);
        if (!reply) return false;
        const xcb_atom_t *atoms = xcb_list_properties_atoms(reply);
        bool found = false;
        for (int i = 0; i < xcb_list_properties_atoms_length(reply); ++i) found |= atoms[i] == atom;
        free(reply);
        return found;
    }

    void apply(QWindow *window, const QRegion &region) override {
        if (!atom) return;
        const auto id = xcb_window_t(window->winId());
        if (region.isEmpty()) {
            xcb_delete_property(c, id, atom);
        } else {
            const qreal scale = window->devicePixelRatio();
            QVector<quint32> data;
            for (const QRect &r : region) {
                const int x = qRound(r.x() * scale), y = qRound(r.y() * scale);
                data << quint32(x) << quint32(y) << quint32(qRound((r.x() + r.width()) * scale) - x)
                     << quint32(qRound((r.y() + r.height()) * scale) - y);
            }
            xcb_change_property(c, XCB_PROP_MODE_REPLACE, id, atom, XCB_ATOM_CARDINAL, 32,
                                uint32_t(data.size()), data.constData());
        }
        xcb_flush(c);
    }

    xcb_connection_t *c;
    xcb_atom_t atom = 0;
};
#endif

// ---- Wayland ----
#if defined(BLUR_WAYLAND)
struct WindowBlur::WaylandBackend : Backend {
    WaylandBackend(wl_display *display, std::function<void()> changed) : changed(std::move(changed)) {
        // On Qt's own event queue, so the answers arrive in the main loop.
        registry = wl_display_get_registry(display);
        wl_registry_add_listener(registry, &registryListener, this);
        wl_display_flush(display);
    }

    ~WaylandBackend() override {
        // At exit Qt may have closed the connection already.
        if (!qGuiApp || QCoreApplication::closingDown()) return;
        release();
        dropEffects();
        dropKde();
        if (compositor) wl_compositor_destroy(compositor);
        wl_registry_destroy(registry);
    }

    bool available() override { return canBlur || kde; }

    void apply(QWindow *window, const QRegion &region) override {
        wl_surface *now = surfaceOf(window);
        if (!now || !compositor) return;
        if (now != surface) release();
        surface = now;
        wl_region *area = nullptr;
        if (!region.isEmpty()) {
            area = wl_compositor_create_region(compositor);
            for (const QRect &r : region) wl_region_add(area, r.x(), r.y(), r.width(), r.height());
        }
        if (effects) {
            if (!effect && area) effect = ext_background_effect_manager_v1_get_background_effect(effects, surface);
            if (effect) ext_background_effect_surface_v1_set_blur_region(effect, area);
        } else if (kde && area) {
            if (kdeBlur) org_kde_kwin_blur_release(kdeBlur);
            kdeBlur = org_kde_kwin_blur_manager_create(kde, surface);
            org_kde_kwin_blur_set_region(kdeBlur, area);
            org_kde_kwin_blur_commit(kdeBlur);
        } else if (kde) {
            org_kde_kwin_blur_manager_unset(kde, surface);
        }
        if (area) wl_region_destroy(area);
    }

    void release() override {
        if (effect) ext_background_effect_surface_v1_destroy(effect);
        if (kdeBlur) org_kde_kwin_blur_release(kdeBlur);
        effect = nullptr;
        kdeBlur = nullptr;
        surface = nullptr;
    }

    static wl_surface *surfaceOf(QWindow *window) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        return reinterpret_cast<wl_surface *>(window->winId());
#else
        return static_cast<wl_surface *>(
            QGuiApplication::platformNativeInterface()->nativeResourceForWindow("surface", window));
#endif
    }

    static wl_display *display() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        auto *app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        return app ? app->display() : nullptr;
#else
        return static_cast<wl_display *>(
            QGuiApplication::platformNativeInterface()->nativeResourceForIntegration("wl_display"));
#endif
    }

    void dropEffects() {
        if (effect) ext_background_effect_surface_v1_destroy(effect);
        if (effects) ext_background_effect_manager_v1_destroy(effects);
        effect = nullptr;
        effects = nullptr;
        canBlur = false;
    }

    void dropKde() {
        if (kdeBlur) org_kde_kwin_blur_release(kdeBlur);
        if (kde) org_kde_kwin_blur_manager_destroy(kde);
        kdeBlur = nullptr;
        kde = nullptr;
    }

    static void added(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
        auto *self = static_cast<WaylandBackend *>(data);
        if (!strcmp(interface, wl_compositor_interface.name)) {
            self->compositor = static_cast<wl_compositor *>(wl_registry_bind(registry, name, &wl_compositor_interface, 1));
        } else if (!strcmp(interface, ext_background_effect_manager_v1_interface.name)) {
            self->effects = static_cast<ext_background_effect_manager_v1 *>(
                wl_registry_bind(registry, name, &ext_background_effect_manager_v1_interface, 1));
            self->effectsName = name;
            ext_background_effect_manager_v1_add_listener(self->effects, &effectsListener, self);
        } else if (!strcmp(interface, org_kde_kwin_blur_manager_interface.name)) {
            self->kde = static_cast<org_kde_kwin_blur_manager *>(
                wl_registry_bind(registry, name, &org_kde_kwin_blur_manager_interface, 1));
            self->kdeName = name;
        } else {
            return;
        }
        self->changed();
    }

    // Switching the desktop's blur off takes the protocol away.
    static void removed(void *data, wl_registry *, uint32_t name) {
        auto *self = static_cast<WaylandBackend *>(data);
        if (self->effects && name == self->effectsName) self->dropEffects();
        else if (self->kde && name == self->kdeName) self->dropKde();
        else return;
        self->changed();
    }

    static void capabilities(void *data, ext_background_effect_manager_v1 *, uint32_t flags) {
        auto *self = static_cast<WaylandBackend *>(data);
        self->canBlur = flags & EXT_BACKGROUND_EFFECT_MANAGER_V1_CAPABILITY_BLUR;
        self->changed();
    }

    static constexpr wl_registry_listener registryListener = {added, removed};
    static constexpr ext_background_effect_manager_v1_listener effectsListener = {capabilities};

    std::function<void()> changed;
    wl_registry *registry = nullptr;
    wl_compositor *compositor = nullptr;
    ext_background_effect_manager_v1 *effects = nullptr;
    ext_background_effect_surface_v1 *effect = nullptr;
    org_kde_kwin_blur_manager *kde = nullptr;
    org_kde_kwin_blur *kdeBlur = nullptr;
    wl_surface *surface = nullptr;
    uint32_t effectsName = 0, kdeName = 0;
    bool canBlur = false;
};
#endif

WindowBlur::WindowBlur(QWidget *window) : QObject(window), m_window(window) {
#if defined(BLUR_X11)
    if (QGuiApplication::platformName() == QLatin1String("xcb"))
        if (auto *x11 = qApp->nativeInterface<QNativeInterface::QX11Application>())
            m_backend = std::make_unique<X11Backend>(x11->connection());
#endif
#if defined(BLUR_WAYLAND)
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        if (auto *display = WaylandBackend::display())
            m_backend = std::make_unique<WaylandBackend>(display, [this] { refresh(); });
#endif
    if (!m_backend) return;
    window->installEventFilter(this);
    refresh();
}

WindowBlur::~WindowBlur() = default;

void WindowBlur::setRegion(const QRegion &region) {
    if (region == m_region) return;
    m_region = region;
    apply();
}

void WindowBlur::refresh() {
    const bool now = m_backend && m_backend->available();
    if (now) apply();
    if (now == m_available) return;
    m_available = now;
    emit availableChanged();
}

void WindowBlur::apply() {
    QWindow *handle = m_window->windowHandle();
    if (!m_backend || !handle || !handle->handle() || !handle->isVisible()) return;
    if (m_handle != handle) {
        handle->installEventFilter(this);
        m_handle = handle;
    }
    m_backend->apply(handle, m_region);
    m_window->update(); // on Wayland the region counts from the next frame
}

bool WindowBlur::eventFilter(QObject *watched, QEvent *event) {
    switch (event->type()) {
    case QEvent::Hide:
        // Wayland drops the surface with the window. A new one comes on show.
        if (watched == m_window) m_backend->release();
        break;
    case QEvent::Show:
        if (watched == m_window) QTimer::singleShot(0, this, &WindowBlur::refresh);
        break;
    case QEvent::WindowActivate:
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    case QEvent::DevicePixelRatioChange:
#endif
        // X11 does not say when the desktop's blur is switched on or off.
        if (watched == m_window) refresh();
        break;
    default:
        break;
    }
    return false;
}
