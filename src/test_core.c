/* Offline C11 tests. Synthetic HID reports only. No OS, HID or input calls.
   gcc -std=c11 -Wall -Wextra -Werror -pedantic core.c test_core.c -lm -o test_core */
#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, __func__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

static const Sensitivity normal = {.speed=100,.scroll=100};

static void devices(void) {
    CHECK(matches(0x28de, 0x1302, 0xff00, 1, 0, 54));
    CHECK(matches(0x28de, 0x1303, 0xff00, 1, -1, 46));
    CHECK(matches(0x28de, 0x1304, 0xff00, 1, -1, 64));
    for (int mi = 0; mi <= 6; ++mi) {
        bool slot = mi >= 2 && mi <= 5;
        CHECK(matches(0x28de, 0x1304, 0xff00, 1, mi, 54) == slot);
        CHECK(matches(0x28de, 0x1305, 0xff00, 1, mi, 54) == slot);
    }
    CHECK(!matches(0x28de, 0x1304, 0xff00, 2, 2, 54)); /* Dock */
    CHECK(!matches(0x28de, 0x1302, 0x0001, 2, 0, 64)); /* Mouse */
    CHECK(!matches(0x28de, 0x1302, 0x0001, 6, 0, 64)); /* Keyboard */
    CHECK(!matches(0x28de, 0x1303, 0xff01, 1, -1, 64));
    CHECK(!matches(0x28de, 0x1302, 0xff00, 1, 0, 45));
    CHECK(!matches(0x28de, 0x1302, 0xff00, 1, 0, MAX_REPORT + 1));
    CHECK(!supported(0x045e, 0x1304));
    CHECK(!supported(0x28de, 0x1102)); /* Original controller */
    CHECK(!supported(0x28de, 0x1142)); /* Original receiver */
    CHECK(!supported(0x28de, 0x1205)); /* Steam Deck */
}

static void feature(void) {
    uint8_t buf[MAX_REPORT + 2];
    const uint8_t expected[64] = {0x01, 0x87, 0x03, 0x09};
    memset(buf, 0xcc, sizeof buf);
    CHECK(!make_feature(NULL, 64));
    CHECK(!make_feature(buf + 1, 5));
    CHECK(!make_feature(buf + 1, MAX_REPORT + 1));
    for (size_t i = 0; i < sizeof buf; ++i) CHECK(buf[i] == 0xcc);
    CHECK(make_feature(buf + 1, 64));
    CHECK(memcmp(buf + 1, expected, sizeof expected) == 0);
    CHECK(buf[0] == 0xcc && buf[65] == 0xcc);
}

static void frames(void) {
    /* Different left/right axes, nonzero pressures, touched pads, A and grips.
       Keep the wire values independent of decoder constants and offsets. */
    uint8_t state[64] = {
        0x42, 0xff, 0x01, 0x00, 0x20, 0x32, 0xd2, 0x04, 0x01, 0x7d,
        0x22, 0x11, 0x44, 0x33, 0x00, 0x80, 0xff, 0x7f,
        0xf0, 0x00, 0x20, 0xd1, 0x34, 0x12, 0x60, 0xf0, 0x40, 0x1f, 0x00, 0x20
    };
    memset(state + 30, 0xa5, sizeof state - 30);
    Sample s;
    CHECK(decode(state, 54, &s));
    CHECK(s.rightArea==8192);
    CHECK(s.buttons == 0x32200001u && s.lt == 1234 && s.rt == 32001);
    CHECK(s.lx == 0x1122 && s.ly == 0x3344);
    CHECK(s.stickX == -32768 && s.stickY == 32767);
    CHECK(s.leftY == -12000 && s.rightX == -4000 && s.rightY == 8000);
    CHECK(decode(state, sizeof state, &s) && s.rightX == -4000);
    memset(state+6,0xff,4);
    CHECK(decode(state,54,&s) && s.lt==-1 && s.rt==-1);

    /* A 46-byte BLE frame, then a padded timestamped frame. The first two
       bytes of the pad section in the latter are a timestamp, not an axis. */
    state[0] = 0x45;
    memset(state + 6, 0, 12);
    CHECK(decode(state, 46, &s));
    CHECK(s.rightArea==8192);
    CHECK(!s.lx && !s.ly);
    CHECK(s.leftY == -12000 && s.rightX == -4000 && s.rightY == 8000);
    Mapper m = {0};
    Motion out = map_sample(&m, s, normal, 0);
    CHECK(!out.dx && !out.dy && !out.wheel && !out.held);
    const uint8_t next[64] = {
        0x47, 0x00, 0x00, 0x02, 0x20, 0x32, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0xad, 0xde,
        0x01, 0x02, 0xc8, 0xe7, 0x56, 0x34, 0x48, 0xf4, 0x28, 0x23, 0x00, 0x10
    };
    CHECK(decode(next, 46, &s));
    CHECK(s.rightArea==4096);
    CHECK(s.buttons == 0x32200200u && !s.stickX && !s.stickY);
    CHECK(decode(next, sizeof next, &s));
    CHECK(s.leftY == -6200 && s.rightX == -3000 && s.rightY == 9000);
    out = map_sample(&m, s, normal, 15);
    CHECK(out.dx == 24 && out.dy == -24 && out.wheel == 1 && out.held == NEXT_BTN);
}

static void filtering(void) {
    uint8_t p[MAX_REPORT + 1] = {0x42, 1};
    Sample s;
    CHECK(!decode(NULL, 54, &s) && !decode(p, 54, NULL));
    CHECK(!lost_report(NULL, 2));
    for (unsigned id = 0; id <= 255; ++id) {
        p[0] = (uint8_t)id;
        bool state = id == 0x42 || id == 0x45 || id == 0x47;
        for (size_t n = 0; n <= MAX_REPORT + 1; ++n)
            CHECK(decode(p, n, &s) == (state && n >= 46 && n <= MAX_REPORT));
        p[1] = 1;
        CHECK(!lost_report(p, 1));
        CHECK(lost_report(p, 2) == (id == 0x46 || id == 0x79));
        CHECK(lost_report(p, 54) == (id == 0x46 || id == 0x79));
        p[1] = 2;
        CHECK(!lost_report(p, 2));
    }
}

static void slots(void) {
    Owner o = {-1, 0};
    uint64_t t = UINT64_C(0xffffffff) - 25;
    CHECK(!expired(&o, t));
    CHECK(claim(&o, 3, t));
    for (int id = 0; id < 3; ++id) CHECK(!claim(&o, id, t + 10));
    CHECK(o.slot == 3 && o.last == t);
    CHECK(claim(&o, 3, t + 30));
    CHECK(!expired(&o, t + 30 + STALE_MS - 1));
    CHECK(expired(&o, t + 30 + STALE_MS));
    /* The caller releases old buttons and clears the slot before handoff. */
    o.slot = -1;
    CHECK(claim(&o, 0, t + 31 + STALE_MS));
    CHECK(!claim(&o, 3, t + 32 + STALE_MS));
    CHECK(o.slot == 0);
}

static int held(Mapper *m, uint32_t buttons, int lt, int rt) {
    Sample s = {.buttons = buttons, .lt = lt, .rt = rt};
    return map_sample(m, s, normal, m->lastMs + 4).held;
}

static void buttons(void) {
    Mapper m = {0};
    CHECK(held(&m, 0, 0, 0) == 0);
    CHECK(held(&m, 0, -1, -32768) == 0);
    const int masks[] = {LMB, RMB, 0, 0, 0, 0, 0, 0, 0, NEXT_BTN,
                         0, 0, 0, 0, 0, 0, 0, 0, 0, BACK_BTN,
                         0, 0, LMB, LMB, 0, 0, MMB, RMB, 0, 0, 0, 0};
    for (unsigned i = 0; i < 32; ++i) {
        CHECK(held(&m, UINT32_C(1) << i, 0, 0) == masks[i]);
        CHECK(held(&m, 0, 0, 0) == 0);
    }
    CHECK(held(&m, PRESS_L | PRESS_R | SHOULDER_L | SHOULDER_R, 18000, 0)
          == (LMB | RMB | MMB | BACK_BTN | NEXT_BTN));
    CHECK(held(&m, 1, 0, 32767) == LMB);
    CHECK(held(&m, 1, 0, 0) == LMB); /* RT released while A still down */
    CHECK(held(&m, 0, 0, 0) == 0);
    CHECK(held(&m, 0, 12799, 12799) == 0);
    CHECK(held(&m, 0, 12800, 12800) == (LMB | RMB));
    CHECK(held(&m, 0, 8700, 8700) == (LMB | RMB));
    CHECK(held(&m, 0, 8699, 9000) == LMB);
    CHECK(held(&m, 0, 9000, 8699) == 0);

    m = (Mapper){0}; /* Simulate reconnect during a drag. */
    CHECK(held(&m, PRESS_L, 0, 20000) == 0);
    CHECK(held(&m, PRESS_L | 2, 0, 20000) == RMB);
    CHECK(held(&m, 0, 0, 0) == 0);
    CHECK(held(&m, PRESS_L, 0, 20000) == (MMB | LMB));
}

static void pads(void) {
    Mapper m = {0};
    Sample s = {.buttons = PAD_L | PAD_R};
    map_sample(&m, s, normal, 0);
    s.rightX = 360+25; s.leftY = -2900;
    Motion z = map_sample(&m, s, normal, 4);
    CHECK(!z.dx && !z.wheel);
    s.rightX += 25; s.leftY -= 2900;
    z = map_sample(&m, s, normal, 8);
    CHECK(z.dx == 1 && z.wheel == -1);
    s.buttons = 0;
    z = map_sample(&m, s, normal, 12);
    CHECK(!z.dx && !z.dy && !z.wheel);
    s.buttons = PAD_L | PAD_R;
    s.rightX = -16000; s.leftY = 5000;
    z = map_sample(&m, s, normal, 16);
    CHECK(!z.dx && !z.wheel); /* New contact must not bridge to prior swipe. */
    s.rightX = 16000; s.leftY = -26000;
    z = map_sample(&m, s, normal, 20);
    CHECK(!z.dx && !z.wheel); /* Reject jumps even with touch flag held. */
    s.rightX -= 360+1000; s.leftY += 5800;
    z = map_sample(&m, s, (Sensitivity){.speed=50,.scroll=200,.reverse=true}, 24);
    CHECK(z.dx == -12 && z.wheel == -2);
    s.rightX += 5000; s.leftY += 5800;
    z = map_sample(&m, s, normal, 124);
    CHECK(!z.dx && !z.wheel); /* Delayed frame */
    s.rightX += 1000;
    z = map_sample(&m, s, normal, 120);
    CHECK(!z.dx); /* Non-monotonic clock */
}

static void pad_click(void) {
    Mapper m={0};
    Sample s={.buttons=PAD_R,.rightX=-2336,.rightY=-44};
    map_sample(&m,s,normal,0);
    s.buttons|=PRESS_R;
    for(int t=4;t<=1000;t+=4) {
        s.rightX=-2336-(t<500?t:1000-t)*2308/500;
        s.rightY=-44+t%240;
        Motion z=map_sample(&m,s,normal,t);
        CHECK(z.held==LMB && !z.dx && !z.dy && !z.tick);
        CHECK(z.click==(t==4));
    }
    s.rightX+=700;
    s.buttons=PAD_R;
    Motion z=map_sample(&m,s,normal,1004);
    CHECK(!z.held && !z.dx && !z.dy && z.click && !z.tick);
    s.rightX+=1000;
    s.rt=32767;
    z=map_sample(&m,s,normal,1008);
    CHECK(z.held==LMB && z.dx==24 && z.tick);
    s.rt=0; s.buttons|=PRESS_R;
    map_sample(&m,s,normal,1012);
    s.rightX+=4000;
    map_sample(&m,s,normal,1016);
    s.rightX+=1000;
    z=map_sample(&m,s,normal,1020);
    CHECK(z.held==LMB && z.dx==24);
}

static int travel(int step) {
    Mapper m = {0};
    Sample s = {.stickX = 32767};
    int total = 0;
    for (int ms = 0; ms <= 240; ms += step)
        total += map_sample(&m, s, normal, ms).dx;
    return total;
}

static void stick(void) {
    Mapper m = {0};
    Sample s = {.stickX = 3900, .stickY = -3900};
    for (int t = 0; t <= 100; t += 4) {
        Motion z = map_sample(&m, s, normal, t);
        CHECK(!z.dx && !z.dy); /* Radial dead zone */
    }
    s.stickX = -32768; s.stickY = 32767;
    Motion z = map_sample(&m, s, normal, 116);
    CHECK(z.dx == -16 && z.dy == -16);
    s.stickX = 0; s.stickY = -32768;
    z = map_sample(&m, s, normal, 180);
    CHECK(!z.dx && z.dy > 44 && z.dy <= 47); /* Integration cap */
    z = map_sample(&m, s, normal, 380);
    CHECK(!z.dx && !z.dy);
    CHECK(travel(4) == travel(15)); /* Puck vs BLE report intervals */
    CHECK(travel(4) >= 345 && travel(4) <= 348);
}

static const Sensitivity desktop={.speed=40,.scroll=100};
static Mapper swipe(int step,int speed,uint32_t action) {
    Mapper m={0};
    for(int t=0;t<=60;t+=step) {
        Sample s={.buttons=PAD_R,.rightX=(t-30)*speed};
        if(t==30 || t==32) s.buttons|=action;
        map_sample(&m,s,desktop,t);
    }
    return m;
}
static int coast(Mapper m,int step) {
    int total=0;
    for(int t=60+step;t<=480;t+=step) {
        Motion z=map_sample(&m,(Sample){0},desktop,t);
        CHECK(!z.held && !z.tick && !z.click && !z.wheel && !z.dy);
        if(t>=396) CHECK(!z.dx);
        total+=z.dx;
    }
    return total;
}
static void inertia(void) {
    Mapper m=swipe(4,200,0);
    int dx=coast(m,4);
    CHECK(dx>=84 && dx<=87);
    CHECK(coast(swipe(15,200,0),15)==dx);
    CHECK(coast(swipe(4,-200,0),4)==-dx);
    CHECK(coast(swipe(4,500,0),4)<=331);
    CHECK(coast(swipe(4,45,0),4)==0);
    CHECK(coast(swipe(4,200,PRESS_RT),4)==0);
    CHECK(coast(swipe(4,200,PRESS_R),4)==0);
    CHECK(coast(swipe(4,200,PAD_L),4)==0);
    Mapper stopped=m;
    for(int t=64;t<=104;t+=4)
        map_sample(&stopped,(Sample){.buttons=PAD_R,.rightX=6000},desktop,t);
    CHECK(!map_sample(&stopped,(Sample){0},desktop,108).dx);
    CHECK(!map_sample(&stopped,(Sample){0},desktop,116).dx);
    Mapper jump=m;
    map_sample(&jump,(Sample){.buttons=PAD_R,.rightX=-32000},desktop,64);
    CHECK(!map_sample(&jump,(Sample){0},desktop,68).dx);
    const Sample brakes[]={{.buttons=PAD_R,.rightX=-9000},{.buttons=PRESS_RT},
        {.buttons=PAD_L},{.stickY=32000},{.buttons=2},{.buttons=PRESS_R}};
    for(unsigned i=0;i<sizeof brakes/sizeof brakes[0];i++) {
        Mapper a=m;
        CHECK(map_sample(&a,(Sample){0},desktop,64).dx>0);
        CHECK(!map_sample(&a,brakes[i],desktop,68).dx);
        CHECK(!map_sample(&a,(Sample){0},desktop,72).dx);
    }
    Mapper delay=m;
    CHECK(!map_sample(&delay,(Sample){0},desktop,110).dx);
    CHECK(!map_sample(&delay,(Sample){0},desktop,114).dx);
    Sensitivity off=desktop; off.noGlide=true;
    CHECK(!map_sample(&m,(Sample){0},off,64).dx);
    CHECK(!map_sample(&m,(Sample){0},desktop,68).dx);
    Mapper diag={0};
    for(int t=0;t<=120;t+=4)
        map_sample(&diag,(Sample){.buttons=PAD_R,.rightX=t*130,.rightY=t*130},desktop,t);
    Motion z=map_sample(&diag,(Sample){0},desktop,124);
    CHECK(z.dx>0 && z.dx==-z.dy);
}

static void aim(void) {
    Mapper m={0};
    Sample s={.buttons=PAD_R};
    map_sample(&m,s,desktop,0);
    for(int t=4;t<=400;t+=4) {
        s.rightX=(t*67)%601-300; s.rightY=(t*43)%601-300;
        Motion z=map_sample(&m,s,desktop,t);
        CHECK(!z.dx && !z.dy && !z.tick);
    }
    int total=0;
    for(int t=4;t<=400;t+=4) {
        s.rightX=3*t; s.rightY=0;
        Motion z=map_sample(&m,s,desktop,400+t);
        CHECK(z.dx>=0 && !z.dy);
        total+=z.dx;
    }
    CHECK(total==8); /* 1200 counts minus the moving band, at 40%. */
    map_sample(&m,(Sample){0},desktop,804);
    s.rightX=-24000;
    CHECK(!map_sample(&m,s,desktop,808).dx);
    s.buttons|=PRESS_R;
    Motion z=map_sample(&m,s,desktop,812);
    CHECK(z.held==LMB && !z.dx && !z.dy && z.click);
}
static Mapper scroll_swipe(int step,int speed,uint32_t action,Sensitivity cfg) {
    Mapper m={0};
    for(int t=0;t<=60;t+=step) {
        Sample s={.buttons=PAD_L,.leftY=(t-30)*speed};
        if(t==30 || t==32) s.buttons|=action;
        map_sample(&m,s,cfg,t);
    }
    return m;
}
static int scroll_tail(Mapper m,int step,Sensitivity cfg) {
    int total=0;
    for(int t=60+step;t<=560;t+=step) {
        Motion z=map_sample(&m,(Sample){0},cfg,t);
        CHECK(!z.held && !z.tick && !z.click && !z.scrollTick && !z.dx && !z.dy);
        if(t>474) CHECK(!z.wheel);
        total+=z.wheel;
    }
    return total;
}
static void scroll_inertia(void) {
    Mapper m=scroll_swipe(4,300,0,desktop);
    int n=scroll_tail(m,4,desktop);
    CHECK(n==4 && scroll_tail(scroll_swipe(15,300,0,desktop),15,desktop)==n);
    CHECK(scroll_tail(scroll_swipe(4,-300,0,desktop),4,desktop)==-n);
    Sensitivity cfg=desktop; cfg.reverse=true;
    CHECK(scroll_tail(scroll_swipe(4,300,0,cfg),4,cfg)==-n);
    cfg.reverse=false; cfg.scroll=200;
    CHECK(scroll_tail(scroll_swipe(4,300,0,cfg),4,cfg)>=2*n);
    cfg=desktop; cfg.noScrollGlide=true;
    CHECK(!scroll_tail(m,4,cfg));
    CHECK(!scroll_tail(scroll_swipe(4,60,0,desktop),4,desktop));
    CHECK(!scroll_tail(scroll_swipe(4,300,PRESS_L,desktop),4,desktop));
    CHECK(!scroll_tail(scroll_swipe(4,300,PRESS_RT,desktop),4,desktop));
    CHECK(!scroll_tail(scroll_swipe(4,300,PAD_R,desktop),4,desktop));
    const Sample brakes[]={{.buttons=PAD_L,.leftY=-19000},{.buttons=PAD_R},
        {.buttons=PRESS_L},{.buttons=PRESS_RT},{.stickX=32000}};
    for(unsigned i=0;i<sizeof brakes/sizeof brakes[0];i++) {
        Mapper a=m;
        int ticks=0;
        for(int t=64;t<=100;t+=4) ticks+=map_sample(&a,(Sample){0},desktop,t).wheel;
        CHECK(ticks>0 && ticks<n);
        CHECK(!map_sample(&a,brakes[i],desktop,104).wheel);
        for(int t=108;t<500;t+=4) CHECK(!map_sample(&a,(Sample){0},desktop,t).wheel);
    }
    CHECK(!map_sample(&m,(Sample){0},desktop,140).wheel);
    CHECK(!map_sample(&m,(Sample){0},desktop,144).wheel);
}

static int scroll_distance(int speed,int step,Sensitivity cfg) {
    Mapper m={0};
    int total=0;
    for(int t=0;t*speed<=60000;t+=step) {
        Sample s={.buttons=PAD_L,.leftY=-30000+t*speed};
        Motion z=map_sample(&m,s,cfg,t);
        total+=z.wheel;
        CHECK(!z.dx && !z.dy && !z.tick && !z.click && !z.held);
    }
    return total;
}
static void scroll_feel(void) {
    CHECK(scroll_distance(50,4,desktop)==8);
    CHECK(scroll_distance(50,15,desktop)==8);
    CHECK(scroll_distance(100,4,desktop)==9);
    CHECK(scroll_distance(200,4,desktop)==10);
    CHECK(scroll_distance(200,15,desktop)==10);
    Sensitivity cfg=desktop;cfg.reverse=true;
    CHECK(scroll_distance(50,4,cfg)==-8);
    CHECK(scroll_distance(200,4,cfg)==-10);
    Mapper m={0};
    Sample s={.buttons=PAD_L};
    CHECK(!map_sample(&m,s,cfg,0).scrollTick);
    for(int t=4;t<=400;t+=4) {
        s.leftY=t%120-60;
        CHECK(!map_sample(&m,s,cfg,t).scrollTick);
    }
    s.leftY=780;
    Motion z=map_sample(&m,s,cfg,404);
    CHECK(z.scrollTick && !z.wheel);
    CHECK(!map_sample(&m,s,cfg,424).scrollTick);
    s.leftY=0;
    CHECK(map_sample(&m,s,cfg,444).scrollTick);
    s.buttons|=PRESS_L;s.leftY=3000;
    z=map_sample(&m,s,cfg,448);
    CHECK(!z.scrollTick && z.held==MMB);
    s.buttons=PAD_L;s.leftY=4900;
    CHECK(!map_sample(&m,s,cfg,452).scrollTick);
    s.leftY=-32000;
    CHECK(!map_sample(&m,s,cfg,456).scrollTick);
    s.leftY=-23000;
    CHECK(!map_sample(&m,s,cfg,556).scrollTick);
    CHECK(!map_sample(&m,(Sample){0},cfg,560).scrollTick);
    CHECK(!map_sample(&m,s,cfg,564).scrollTick);
}
static const Sensitivity direct={.speed=40,.scroll=100,.directRight=true};
static void direct_motion(void) {
    Mapper m={0};
    Sample s={.buttons=PAD_R};
    CHECK(!map_sample(&m,s,direct,0).dx);
    int total=0;
    for(int t=1;t<=20;++t) {
        s.rightX=t*1000; s.rightY=-s.rightX;
        Motion z=map_sample(&m,s,direct,t*4);
        CHECK(z.dy==z.dx && !z.held);
        total+=z.dx;
    }
    CHECK(total==191);
    for(int t=84;t<=400;t+=4) {
        Motion z=map_sample(&m,(Sample){0},direct,t);
        CHECK(!z.dx && !z.dy && !z.tick && !m.ball.duration);
    }
    s.rightX=-20000;
    CHECK(!map_sample(&m,s,direct,404).dx);
    s.rightX+=100;
    CHECK(map_sample(&m,s,direct,408).dx==1); /* remainder survived lift */
    CHECK(!map_sample(&m,s,desktop,412).dx);
    s.rightX+=130;
    CHECK(!map_sample(&m,s,desktop,416).dx);
    CHECK(!map_sample(&m,s,direct,420).dx);
    /* A profile switch must kill ongoing right inertia without killing scroll. */
    m.ball.duration=250; m.ball.vx=2; m.direct.enabled=false;
    CHECK(!map_sample(&m,(Sample){0},direct,424).dx && !m.ball.duration);
    Mapper a={0},b={0};
    for(int t=0;t<500;t+=4) {
        Sample l={.buttons=t<84?PAD_L:0,.leftY=t<84?200*t:0};
        Motion x=map_sample(&a,l,direct,t),y=map_sample(&b,l,desktop,t);
        CHECK(x.wheel==y.wheel && x.scrollTick==y.scrollTick);
        if(t==100) CHECK(a.scrollBall.duration>0);
    }
}
static void direct_press(void) {
    Mapper m={0};
    Sample s={.buttons=PAD_R,.rightArea=1799};
    for(int t=0;t<24;t+=4) CHECK(!map_sample(&m,s,direct,t).held);
    s.rightArea=1800;
    CHECK(!map_sample(&m,s,direct,24).held);
    s.rightArea=10;
    CHECK(!map_sample(&m,s,direct,28).held);
    s.rightArea=1800;
    CHECK(!map_sample(&m,s,direct,32).held);
    Motion z=map_sample(&m,s,direct,36);
    CHECK(z.held==LMB && !z.click);
    s.rightX=1000;
    z=map_sample(&m,s,direct,40);
    CHECK(z.click && z.held==LMB && z.dx==9 && !z.tick);
    s.buttons|=PRESS_R; s.rightArea=0;
    for(int t=44;t<100;t+=4) {
        z=map_sample(&m,s,direct,t);
        CHECK(z.held==LMB && !z.click && !z.tick);
    }
    s.buttons=0;
    for(int t=100;t<=116;t+=4) {
        z=map_sample(&m,s,direct,t);
        CHECK((z.held==LMB)==(t==100) && z.click==(t==116));
    }
    s.buttons=PAD_R|PRESS_R;
    m=(Mapper){0};
    for(int t=0;t<40;t+=4) {
        z=map_sample(&m,s,direct,t);
        CHECK(!z.held && !z.click);
    }
    s.buttons=PAD_R;
    CHECK(!map_sample(&m,s,direct,40).held);
    s.buttons|=PRESS_RT;
    z=map_sample(&m,s,direct,44);
    CHECK(z.held==LMB && !z.click);
    s.buttons=0;
    CHECK(!map_sample(&m,s,direct,48).held);
}
static void direct_ticks(void) {
    Mapper m={0};
    Sample s={.buttons=PAD_R};
    for(int t=0;t<48;t+=4) {
        s.rightX=t*200;
        CHECK(!map_sample(&m,s,direct,t).tick);
    }
    s.rightX+=3500;
    CHECK(!map_sample(&m,s,direct,48).tick);
    s.rightX+=3000;
    CHECK(map_sample(&m,s,direct,52).tick);
    for(int t=56;t<=100;t+=4) {
        s.rightX-=900;
        CHECK(!map_sample(&m,s,direct,t).tick);
    }
    s.rightX-=50;
    CHECK(map_sample(&m,s,direct,104).tick);
    s.rightArea=901;
    for(int t=108;t<=180;t+=4) {
        s.rightX-=400;
        CHECK(!map_sample(&m,s,direct,t).tick);
    }
    s.rightArea=0;
    s.rightX+=8000;
    CHECK(!map_sample(&m,s,direct,184).tick);
    CHECK(!map_sample(&m,(Sample){0},direct,188).tick);
}
static void battery_frames(void) {
    uint8_t raw[54]={0x43,1,74};
    Battery b={0};
    CHECK(decode_battery(raw,sizeof raw,&b) && b.percent==74 && b.state==ON_BATTERY);
    CHECK(!decode_battery(NULL,3,&b) && !decode_battery(raw,3,NULL));
    CHECK(!decode_battery(raw,2,&b) && !decode_battery(raw,MAX_REPORT+1,&b));
    raw[0]=0x42; CHECK(!decode_battery(raw,54,&b));
    raw[0]=0x43; raw[1]=0; CHECK(!decode_battery(raw,3,&b));
    raw[1]=2; raw[2]=101; CHECK(!decode_battery(raw,3,&b) && b.percent==74);
    raw[2]=0; CHECK(decode_battery(raw,3,&b) && !b.percent && b.state==CHARGING);
    raw[1]=4; raw[2]=100; CHECK(decode_battery(raw,3,&b) && b.percent==100 && b.state==CHARGED);
}
static void notifications(void) {
    LinkMonitor m={0};
    CHECK(!observe_link(&m,true,false,0));
    CHECK(!observe_link(&m,true,true,10));
    CHECK(!observe_link(&m,true,false,100));
    CHECK(!observe_link(&m,true,true,200));
    CHECK(observe_link(&m,true,true,450)==LINK_UP);
    CHECK(!observe_link(&m,true,true,500));
    CHECK(!observe_link(&m,true,false,600));
    CHECK(!observe_link(&m,true,true,1600));
    CHECK(!observe_link(&m,true,false,1700));
    CHECK(observe_link(&m,true,false,2950)==LINK_DOWN);
    CHECK(!observe_link(&m,true,false,3000));
    CHECK(!observe_link(&m,true,true,3100));
    CHECK(observe_link(&m,true,true,3400)==LINK_UP);
    CHECK(!observe_link(&m,false,false,3500));
    CHECK(!observe_link(&m,true,false,6000));
    CHECK(!observe_link(&m,true,true,6600));
    CHECK(!observe_link(&m,true,true,7100) && m.connected);
    CHECK(!observe_link(&m,false,false,7300));
    CHECK(!observe_link(&m,true,false,8000));
    CHECK(!observe_link(&m,true,false,11000) && !m.connected);
    CHECK(!observe_link(&m,true,true,11500));
    CHECK(observe_link(&m,true,true,11800)==LINK_UP);
}
int main(void) {
    devices(); feature(); frames(); filtering(); slots(); buttons(); pads(); stick(); pad_click();
    inertia(); aim(); scroll_inertia(); scroll_feel();
    direct_motion(); direct_press(); direct_ticks();
    battery_frames(); notifications();
    puts("Steam Controller Desktop offline tests passed (18 groups).");
    return EXIT_SUCCESS;
}
