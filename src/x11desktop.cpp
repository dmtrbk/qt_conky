#include "x11desktop.h"

#include <QGuiApplication>
#include <QWindow>

#include <cstdlib>

#if defined(QT_CONKY_HAVE_XCB)
#include <xcb/xcb.h>
#include <xcb/xcb_ewmh.h>
#include <QtGui/qguiapplication_platform.h>
#endif

void applyX11DesktopHints(QWindow *window, bool desktopType)
{
#if defined(QT_CONKY_HAVE_XCB)
    if (!window)
        return;
    auto *x11 = qApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !x11->connection())
        return;

    xcb_connection_t *connection = x11->connection();
    const xcb_window_t wid = static_cast<xcb_window_t>(window->winId());

    xcb_ewmh_connection_t ewmh;
    xcb_intern_atom_cookie_t *cookie = xcb_ewmh_init_atoms(connection, &ewmh);
    if (!xcb_ewmh_init_atoms_replies(&ewmh, cookie, nullptr))
        return;

    xcb_atom_t type = desktopType ? ewmh._NET_WM_WINDOW_TYPE_DESKTOP
                                  : ewmh._NET_WM_WINDOW_TYPE_NORMAL;
    xcb_ewmh_set_wm_window_type(&ewmh, wid, 1, &type);

    xcb_atom_t states[] = {
        ewmh._NET_WM_STATE_BELOW,
        ewmh._NET_WM_STATE_STICKY,
        ewmh._NET_WM_STATE_SKIP_TASKBAR,
        ewmh._NET_WM_STATE_SKIP_PAGER,
    };
    xcb_ewmh_set_wm_state(&ewmh, wid, 4, states);
    for (xcb_atom_t state : states) {
        xcb_ewmh_request_change_wm_state(&ewmh, 0, wid, XCB_EWMH_WM_STATE_ADD, state, XCB_ATOM_NONE,
                                         XCB_EWMH_CLIENT_SOURCE_TYPE_NORMAL);
    }
    xcb_ewmh_request_change_wm_state(&ewmh, 0, wid, XCB_EWMH_WM_STATE_REMOVE, ewmh._NET_WM_STATE_FULLSCREEN,
                                     XCB_ATOM_NONE, XCB_EWMH_CLIENT_SOURCE_TYPE_NORMAL);
    xcb_ewmh_set_wm_desktop(&ewmh, wid, 0xFFFFFFFFu);
    xcb_ewmh_request_change_wm_desktop(&ewmh, 0, wid, 0xFFFFFFFFu, XCB_EWMH_CLIENT_SOURCE_TYPE_NORMAL);

    const char wmClass[] = "qt_widjet\0qt_widjet";
    xcb_change_property(connection, XCB_PROP_MODE_REPLACE, wid, XCB_ATOM_WM_CLASS,
                        XCB_ATOM_STRING, 8, sizeof(wmClass), wmClass);

    xcb_flush(connection);
    xcb_ewmh_connection_wipe(&ewmh);
#else
    Q_UNUSED(window);
    Q_UNUSED(desktopType);
#endif
}

void moveX11Window(QWindow *window, const QRect &rect)
{
#if defined(QT_CONKY_HAVE_XCB)
    if (!window || !rect.isValid())
        return;
    auto *x11 = qApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !x11->connection())
        return;

    xcb_connection_t *connection = x11->connection();
    const xcb_window_t wid = static_cast<xcb_window_t>(window->winId());
    xcb_get_geometry_reply_t *current = xcb_get_geometry_reply(connection, xcb_get_geometry(connection, wid), nullptr);
    const bool already = current && current->x == rect.x() && current->y == rect.y()
        && current->width == rect.width() && current->height == rect.height();
    std::free(current);
    if (already)
        return;

    const uint32_t values[] = {
        static_cast<uint32_t>(rect.x()),
        static_cast<uint32_t>(rect.y()),
        static_cast<uint32_t>(rect.width()),
        static_cast<uint32_t>(rect.height()),
    };
    // Mutter принимает координаты, только если окно в этот момент скрыто.
    xcb_unmap_window(connection, wid);
    xcb_configure_window(connection, wid,
                         XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH
                             | XCB_CONFIG_WINDOW_HEIGHT,
                         values);

    xcb_ewmh_connection_t ewmh;
    xcb_intern_atom_cookie_t *cookie = xcb_ewmh_init_atoms(connection, &ewmh);
    if (xcb_ewmh_init_atoms_replies(&ewmh, cookie, nullptr)) {
        const auto flags = static_cast<xcb_ewmh_moveresize_window_opt_flags_t>(
            XCB_EWMH_MOVERESIZE_WINDOW_X | XCB_EWMH_MOVERESIZE_WINDOW_Y | XCB_EWMH_MOVERESIZE_WINDOW_WIDTH
            | XCB_EWMH_MOVERESIZE_WINDOW_HEIGHT);
        xcb_ewmh_request_moveresize_window(&ewmh, 0, wid, XCB_GRAVITY_NORTH_WEST,
                                           XCB_EWMH_CLIENT_SOURCE_TYPE_NORMAL, flags,
                                           static_cast<uint32_t>(rect.x()), static_cast<uint32_t>(rect.y()),
                                           static_cast<uint32_t>(rect.width()), static_cast<uint32_t>(rect.height()));
        xcb_ewmh_connection_wipe(&ewmh);
    }
    xcb_map_window(connection, wid);
    xcb_flush(connection);
#else
    Q_UNUSED(window);
    Q_UNUSED(rect);
#endif
}
