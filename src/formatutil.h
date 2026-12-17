#pragma once

#include <QString>
#include <QtGlobal>

inline QString humanBytes(double bytes)
{
    static const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = bytes < 0 ? 0 : bytes;
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    const int digits = (unit == 0 || value >= 10.0) ? 0 : 1;
    return QString::number(value, 'f', digits) + QLatin1String(units[unit]);
}

inline QString humanRate(double bytesPerSec)
{
    return humanBytes(bytesPerSec);
}
