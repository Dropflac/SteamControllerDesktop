/* Steam Controller Desktop, protocol decoder and mouse mapping. ISO C11, no Windows dependencies. */
#ifndef PUCK_CORE_H
#define PUCK_CORE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { WIRED=0x1302, BLE=0x1303, PUCK=0x1304, NEREID=0x1305, VALVE=0x28de };
enum { LMB=1, RMB=2, MMB=4, BACK_BTN=8, NEXT_BTN=16 };
enum { PAD_R=1u<<21, PAD_L=1u<<25, PRESS_R=1u<<22, PRESS_L=1u<<26,
       PRESS_RT=1u<<23, PRESS_LT=1u<<27, SHOULDER_L=1u<<19, SHOULDER_R=1u<<9 };
enum { STALE_MS=450, FEATURE_MS=2500, MAX_REPORT=256 };
enum { BATTERY_MS=20000, ON_BATTERY=1, CHARGING=2, CHARGED=4 };
typedef struct { uint8_t state,percent; } Battery;
typedef enum { LINK_QUIET,LINK_UP,LINK_DOWN } LinkEvent;
typedef struct {
    uint64_t deadline;
    bool connected,suspended;
} LinkMonitor;
bool decode_battery(const uint8_t *p,size_t n,Battery *out);
LinkEvent observe_link(LinkMonitor *m,bool monitoring,bool live,uint64_t now);
typedef struct {
    uint32_t buttons;
    int lt,rt,stickX,stickY,leftY,rightX,rightY;
    int lx,ly,rightArea;
} Sample;
typedef struct { int speed,scroll; bool reverse,noGlide,noScrollGlide,directRight; } Sensitivity;
typedef struct { double ms; int x,y; } Contact;
enum { TRACK_SAMPLES=16 };
typedef struct {
    Contact path[TRACK_SAMPLES];
    unsigned next,count;
    bool blocked;
    double vx,vy,elapsed,duration;
} Trackball;
typedef struct {
    float subX,subY;
    double distance,nextTickMs;
    int x,y,contactDelay,releaseDelay,idle,buttonFrames,feedbackFrames;
    bool enabled,pressed,feedbackDown,blocked;
} DirectPad;
typedef struct {
    Sample prev;
    Trackball ball,scrollBall;
    DirectPad direct;
    double xRest,yRest,wRest,scrollRate,rateWindow;
    double lastMs;
    int heldBack,pressX,pressY,tickX,tickY,aimX,aimY,scrollTickY;
    bool started,ltDown,rtDown,padDrag;
} Mapper;
typedef struct { int dx,dy,wheel,held; bool tick,click,scrollTick; } Motion;
typedef struct {int slot; uint64_t last;} Owner;

bool supported(uint16_t vid, uint16_t pid);
bool matches(uint16_t vid,uint16_t pid,uint16_t page,uint16_t usage,int mi,int bytes);
bool decode(const uint8_t *p,size_t n, Sample *s);
bool lost_report(const uint8_t *p, size_t n);
bool make_feature(uint8_t *buf,size_t n);
bool expired(const Owner *o,uint64_t now);
bool claim(Owner *o,int id,uint64_t now);
Motion map_sample(Mapper *m,Sample s,Sensitivity cfg,double ms);
#endif
