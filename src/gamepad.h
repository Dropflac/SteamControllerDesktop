/* Portable 2026 Steam Controller to Xbox 360 report conversion. */
#ifndef PUCK_GAMEPAD_H
#define PUCK_GAMEPAD_H
#include "core.h"

#define REAR_R5 (1u << 8)

typedef struct {
    uint16_t buttons;
    uint8_t lt,rt;
    int16_t lx,ly,rx,ry;
} PadReport;

PadReport map_gamepad(Sample s);

/* Zero-initialize once per controller. Keep this state across a mode change. */
typedef struct {
    uint64_t start,last;
    bool timing,latched;
} ModeChord;

/* Pass every sample, using monotonic milliseconds. */
bool toggle_chord(ModeChord *c,uint32_t buttons,uint64_t now);

#endif
