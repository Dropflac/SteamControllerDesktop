/* One optional virtual Xbox 360 target, owned by the HID reader thread. */
#ifndef PUCK_XBUS_H
#define PUCK_XBUS_H
#include "app.h"
#include "gamepad.h"

enum BusStep { BUS_IDLE, BUS_FIND, BUS_OPEN, BUS_VERSION, BUS_ADD, BUS_WAIT, BUS_SEND, BUS_LIVE };
typedef struct {
    HANDLE device,complete;
    OVERLAPPED starting;
    DWORD waitArgs[2],number;
    ULONGLONG deadline,nextIndex,heartbeat,retrySince;
    bool pending,ready,sent;
    int player;             /* 1..4 if verified via XInput, 0 otherwise */
    PadReport last;
    DWORD step;
} Xbox;

bool bus_present(void);
DWORD bus_tick(Xbox *bus,PadReport value,ULONGLONG now);
void bus_close(Xbox *bus);
#endif
