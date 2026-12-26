#include "gamepad.h"

_Static_assert(sizeof(PadReport) == 12 && offsetof(PadReport,lt) == 2 &&
               offsetof(PadReport,lx) == 4 && offsetof(PadReport,ry) == 10,
               "Unexpected Xbox 360 report layout");

/* The hardware sends a signed trigger value in the range 0..32767. */
static uint8_t trigger(int value) {
    if (value <= 0) return 0;
    if (value >= 32767) return 255;
    return (uint8_t)((value * 255u + 16383u) / 32767u);
}

PadReport map_gamepad(Sample s) {
    /* Bit indices start at byte 2 of the HID report. Physical Menu (right)
       is Start, View (left) is Back. Steam maps to the XUSB Guide bit. */
    static const struct { unsigned bit; uint16_t mask; } map[] = {
        {0,  0x1000}, {1, 0x2000}, {2, 0x4000}, {3, 0x8000}, /* A B X Y */
        {13, 0x0001}, {10,0x0002}, {12,0x0004}, {11,0x0008}, /* Up Down Left Right */
        {6,  0x0010}, {14,0x0020},                            /* Start Back */
        {15, 0x0040}, {5, 0x0080},                            /* L3 R3 */
        {19, 0x0100}, {9, 0x0200},                            /* LB RB */
        {16, 0x0400}                                          /* Guide */
    };
    PadReport pad = {0};
    for (size_t i = 0; i < sizeof map / sizeof map[0]; ++i) {
        if (s.buttons & (UINT32_C(1) << map[i].bit)) pad.buttons |= map[i].mask;
    }
    pad.lt = trigger(s.lt);
    pad.rt = trigger(s.rt);
    /* Both protocols use positive Y for up. Do not apply a mouse dead zone. */
    pad.lx = (int16_t)s.lx;
    pad.ly = (int16_t)s.ly;
    pad.rx = (int16_t)s.stickX;
    pad.ry = (int16_t)s.stickY;
    return pad;
}

bool toggle_chord(ModeChord *c,uint32_t buttons,uint64_t now) {
    const uint32_t pair = (1u << 17) | (1u << 7); /* L4 + R4 */
    /* Ignore capacitive contact and firmware status bits. Any other
       physical button, including Steam or a lower paddle, cancels timing. */
    const uint32_t clicks = 0x000fffffu | PRESS_L | PRESS_R | PRESS_LT | PRESS_RT;
    if (!(buttons & pair)) c->latched = false;
    if (c->latched || (buttons & clicks) != pair) {
        c->timing = false;
        return false;
    }
    if (!c->timing || now < c->last || now - c->last > 200) {
        c->timing = true;
        c->start = now;
    }
    c->last = now;
    if (now - c->start < 1200) return false;
    c->timing = false;
    c->latched = true;
    return true;
}
