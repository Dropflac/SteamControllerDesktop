#ifndef PUCK_WIN_H
#define PUCK_WIN_H
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "gamepad.h"
#include "keys.h"
#include "quick.h"
#define VERSION L"0.4.0"
typedef enum { CLICK_NONE,CLICK_SOFT,CLICK_CLEAR,CLICK_STRONG,CLICK_SINGLE } ClickPulse;
typedef enum {LOOKING,WAITING,ACTIVE,PAUSE,STEAM,LOCKED,NOACCESS,FEATURE_ERR,INPUT_ERR,PROBE_ERR} State;
typedef struct {
    State state;
    Battery battery;
    KeyView keys;
    QuickView quick;
    unsigned sleepFailures;
    int vendorCount,channels,puckChannels,pid,mi,id,bytes,featureBytes,lastId;
    int held;
    bool padR,padL,stick;
    unsigned long openError,featureError,inputError,readError;
    uint64_t frames,packets;
    bool xbox,tempMouse,xReady,neutral;
    int player;
    DWORD busStep,busError,tickError,ticks,scrollTicks;
    PadReport pad;
} Info;
typedef struct {
    Sensitivity cfg;
    bool paused,readOnly,noTicks,noScrollTicks;
    ClickPulse pressPulse;
} Prefs;

bool start_reader(Prefs prefs);
void set_prefs(Prefs prefs,bool reopen);
void select_mode(bool xbox);
void stop_reader(void);
Info snapshot(void);
#endif
