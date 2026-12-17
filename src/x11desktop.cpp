#include "x11desktop.h"

#include <QGuiApplication>
#include <QWindow>

#if defined(GOTHAM_HAVE_XCB)
#include <xcb/xcb.h>
#include <xcb/xcb_ewmh.h>
#include <QtGui/qguiapplication_platform.h>
#endif

void applyX11DesktopHints(QWindow *window, bool desktopType)
{
#if defined(GOTHAM_HAVE_XCB)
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
    xcb_ewmh_set_wm_desktop(&ewmh, wid, 0xFFFFFFFFu);

    const char wmClass[] = "gotham-desk\0Gotham Desk";
    xcb_change_property(connection, XCB_PROP_MODE_REPLACE, wid, XCB_ATOM_WM_CLASS,
                        XCB_ATOM_STRING, 8, sizeof(wmClass), wmClass);

    xcb_flush(connection);
    xcb_ewmh_connection_wipe(&ewmh);
#else
    Q_UNUSED(window);
    Q_UNUSED(desktopType);
#endif
}
