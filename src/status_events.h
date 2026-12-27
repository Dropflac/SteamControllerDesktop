/* Keep transient missing HID samples from re-arming alerts. */
#ifndef SCD_STATUS_EVENTS_H
#define SCD_STATUS_EVENTS_H
#include "core.h"

typedef enum { CONTROL_UNKNOWN, CONTROL_APP, CONTROL_STEAM } ControlOwner;
typedef struct { ControlOwner owner; unsigned warned; } StatusEvents;

static inline bool owner_changed(StatusEvents *events,ControlOwner next) {
    if(next==CONTROL_UNKNOWN) return false;
    ControlOwner prev=events->owner;
    events->owner=next;
    return prev!=CONTROL_UNKNOWN && prev!=next;
}
static inline unsigned battery_band(Battery b) {
    if(b.state!=ON_BATTERY || b.percent>20) return 0;
    return b.percent<=5?3u:b.percent<=10?2u:1u;
}
static inline bool low_alert(StatusEvents *events,Battery b) {
    /* Ignore brief rebounds at 5/10/20 and gaps during a Steam handoff.
       A charging report or recovery above 22% starts a new cycle. */
    if(b.state==CHARGED || b.state==CHARGING || (b.state==ON_BATTERY && b.percent>22))
        events->warned=0;
    unsigned level=battery_band(b);
    if(level<=events->warned) return false;
    events->warned=level;
    return true;
}
static inline bool release_due(uint32_t now,uint32_t last) {
    return !last || now<last || now-last>=24u*60u;
}
#endif
