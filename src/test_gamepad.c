/* Standalone synthetic tests. No device, driver or operating system required.
   gcc -std=c11 -Wall -Wextra -Werror -pedantic core.c gamepad.c test_gamepad.c -lm -o test_gamepad */
#include "gamepad.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, __func__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

static void buttons(void) {
    /* Expected XUSB word when a single bit in each wire byte is active.
       Include unused bits, grip sensors and the separate trigger clicks. */
    const uint16_t expected[32] = {
        0x1000,0x2000,0x4000,0x8000,0,0x0080,0x0010,0,
        0,0x0200,0x0002,0x0008,0x0004,0x0001,0x0020,0x0040,
        0x0400,0,0,0x0100,0,0,0,0,
        0,0,0,0,0,0,0,0
    };
    for (unsigned bit = 0; bit < 32; ++bit) {
        PadReport p = map_gamepad((Sample){.buttons = UINT32_C(1) << bit});
        CHECK(p.buttons == expected[bit]);
        CHECK(!p.lt && !p.rt && !p.lx && !p.ly && !p.rx && !p.ry);
    }
    CHECK(map_gamepad((Sample){.buttons = UINT32_MAX}).buttons == 0xf7ff);
    CHECK(map_gamepad((Sample){0}).buttons == 0);
    CHECK(REAR_R5 == 0x100);
}

static void analog(void) {
    PadReport p = map_gamepad((Sample){.lt = INT_MIN, .rt = INT_MAX});
    CHECK(p.lt == 0 && p.rt == 255);
    int last = -1;
    for (int i = 0; i <= 32767; ++i) {
        p = map_gamepad((Sample){.lt = i, .rt = 32767 - i});
        CHECK(p.lt >= last && p.lt <= last + 1);
        CHECK(p.rt == 255 - p.lt);
        CHECK(p.lt == (int)(i * (255.0 / 32767.0) + 0.5));
        last = p.lt;
    }
    CHECK(last == 255);
    for (int i = -32768; i <= 32767; ++i) {
        int j = -1 - i;
        p = map_gamepad((Sample){
            .lx = i, .ly = j, .stickX = j, .stickY = i,
            .rightX = -12345, .rightY = 4321, .leftY = 30000
        });
        CHECK(p.lx == i && p.ly == j && p.rx == j && p.ry == i);
    }
}

static void reports(void) {
    /* The three report variants must use the same buttons, triggers and
       sticks even when timestamp/pad bytes and Windows padding are present. */
    uint8_t raw[64] = {
        0x42, 0xab, 0x61, 0x32, 0x09, 0x30, 0x00, 0x40, 0xff, 0xff,
        0x00, 0x80, 0xff, 0x7f, 0xfe, 0xff, 0x01, 0x00,
        0xcd, 0xab, 0x56, 0x78, 0x12, 0x34, 0x99, 0x88, 0x77, 0x66
    };
    const uint8_t ids[] = {0x42, 0x45, 0x47};
    for (size_t i = 0; i < sizeof ids; ++i) {
        raw[0] = ids[i];
        for (size_t n = i == 0 ? 54 : 46; n <= sizeof raw; ++n) {
            Sample s;
            CHECK(decode(raw, n, &s));
            PadReport p = map_gamepad(s);
            CHECK(p.buttons == 0x1795 && p.lt == 128 && p.rt == 0);
            CHECK(p.lx == -32768 && p.ly == 32767 && p.rx == -2 && p.ry == 1);
        }
    }
    raw[2] = 0; raw[3] = 0x40; raw[4] = 0; /* View alone */
    raw[8] = 0xff; raw[9] = 0x7f;
    Sample s;
    CHECK(decode(raw, 46, &s));
    PadReport p = map_gamepad(s);
    CHECK(p.buttons == 0x0020 && p.rt == 255);
}

enum { R4 = 0x80, L4 = 0x20000, PAIR = L4 | R4 };

static void chord(void) {
    ModeChord c = {0};
    /* Start at t=0. Capacitive contacts/status bits may fluctuate. */
    for (int t = 0; t < 1200; t += 200)
        CHECK(!toggle_chord(&c, PAIR | 0x33300000u, t));
    CHECK(!toggle_chord(&c, PAIR, 1199));
    CHECK(toggle_chord(&c, PAIR, 1200));
    CHECK(!toggle_chord(&c, PAIR, 1200));
    for (int t = 1215; t <= 3600; t += 15) CHECK(!toggle_chord(&c, PAIR, t));
    /* Releasing only one button, even across a pause, must not rearm. */
    CHECK(!toggle_chord(&c, R4, 3700));
    CHECK(!toggle_chord(&c, L4, 3800));
    for (int t = 5000; t <= 7000; t += 100) CHECK(!toggle_chord(&c, PAIR, t));
    CHECK(!toggle_chord(&c, 0x30000000u, 7010));
    CHECK(!toggle_chord(&c, L4, 7020));
    for (int t = 7040; t < 8240; t += 4) CHECK(!toggle_chord(&c, PAIR, t));
    CHECK(toggle_chord(&c, PAIR, 8240));
}

static void chord_guards(void) {
    const uint32_t extras[] = {
        0x10000, 0x40000, 0x100, 0x10, 0x1, 0x80000, 0x400000, 0x8000000
    };
    for (size_t i = 0; i < sizeof extras / sizeof extras[0]; ++i) {
        ModeChord c = {0};
        for (int t = 0; t < 1100; t += 100) CHECK(!toggle_chord(&c, PAIR, t));
        for (int t = 1100; t < 3000; t += 100)
            CHECK(!toggle_chord(&c, PAIR | extras[i], t));
        for (int t = 3000; t < 4200; t += 100) CHECK(!toggle_chord(&c, PAIR, t));
        CHECK(toggle_chord(&c, PAIR, 4200));
    }
    ModeChord c = {0};
    uint64_t base = UINT64_C(0xffffffff) - 500;
    for (int t = 0; t <= 1000; t += 200) CHECK(!toggle_chord(&c, PAIR, base + t));
    /* 201 ms of lost samples invalidates the first 1000 ms. */
    for (int t = 1201; t < 2401; t += 100) CHECK(!toggle_chord(&c, PAIR, base + t));
    CHECK(toggle_chord(&c, PAIR, base + 2401));
    c = (ModeChord){0};
    CHECK(!toggle_chord(&c, PAIR, 1000));
    CHECK(!toggle_chord(&c, PAIR, 999));
    CHECK(!toggle_chord(&c, PAIR, 99999));
}

int main(void) {
    buttons(); analog(); reports(); chord(); chord_guards();
    puts("Steam Controller Desktop offline Xbox tests passed (5 groups).");
    return EXIT_SUCCESS;
}
