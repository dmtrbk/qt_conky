#pragma once

#include <QRect>

class QWindow;

void applyX11DesktopHints(QWindow *window, bool desktopType);
void moveX11Window(QWindow *window, const QRect &rect);
