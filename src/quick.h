/* Quick actions in the desktop mouse layer. No platform I/O here. */
#ifndef DESKTOP_QUICK_H
#define DESKTOP_QUICK_H
#include "core.h"

enum { REAR_L5=1u<<18, QUICK_OPEN_MS=600, QUICK_SLEEP_MS=1500 };
typedef enum {
    QUICK_NONE,
    /* The next nine values follow the row-major order of the tiles. */
    QUICK_QUIETER, QUICK_PLAY, QUICK_LOUDER,
    QUICK_PREVIOUS, QUICK_KEYBOARD, QUICK_NEXT,
    QUICK_SWITCH, QUICK_DESKTOP, QUICK_CAPTURE,
    QUICK_SLEEP
} QuickAction;
typedef struct {
    bool open,confirm;
    int index;
    unsigned hold;
} QuickView;
typedef struct {
    QuickView view;
    uint32_t previous,direction;
    uint64_t last,start,moveAt,repeatAt,visibleAt,hiddenAt;
    bool started,timing,armed,holding,capturing;
} QuickMenu;
typedef struct { bool consumes,tick; QuickAction action; } QuickOutput;

/* shown means the UI acknowledged the current view, including selection. */
QuickOutput quick_step(QuickMenu *menu,Sample sample,uint64_t now,bool shown);
/* UI thread: acknowledge a successful paint, keep alive while visible,
   and acknowledge hiding before a screen capture. Implemented in reader.c. */
void quick_view_shown(QuickView view);
#endif
