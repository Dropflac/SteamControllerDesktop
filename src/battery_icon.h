#ifndef PUCK_BATTERY_ICON_H
#define PUCK_BATTERY_ICON_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "core.h"

/* Pixel size of a square tray icon. The caller owns a non-null result
   and releases it with DestroyIcon. Use the app icon for unknown status. */
HICON make_battery_icon(Battery battery,int size);
#endif
