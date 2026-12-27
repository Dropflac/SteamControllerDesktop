/* Simulated HID and timing. Compile with tests/run.sh on Linux.
   Include the actual reader state, mapping and transition functions.
   Win32 enumeration, scheduling and real driver I/O stay outside this test. */
#include "xbus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int valid=1,writeEnabled=1,nSent,nSet,nowTick;
static DWORD lasterr;
static INPUT sent[512];
static void SetLastError(DWORD e){lasterr=e;}
static DWORD GetLastError(void){return lasterr;}
static int SendInput(int count,INPUT *i,int sz){
    assert(count==1 && sz==sizeof(INPUT) && nSent<512);
    if(!valid){lasterr=5;return 0;}
    sent[nSent++]=*i;return 1;
}
static bool HidD_SetFeature(HANDLE h,BYTE *ptr,int size){
    assert(h==33||h==11); assert(size==64);
    const BYTE cmd[64]={1,0x87,3,9};
    assert(!memcmp(ptr,cmd,sizeof(cmd)));
    nSet++; if(!writeEnabled) lasterr=5;return writeEnabled;
}
static void QueryPerformanceCounter(LARGE_INTEGER *counter){ counter->QuadPart=nowTick; }
enum { ERROR_IO_PENDING=997,ERROR_IO_INCOMPLETE=996 };
static int tickWrites,tickMode,tickCancel;
enum { RIGHT_MOVE,RIGHT_CLICK,LEFT_SCROLL,RIGHT_CLEAR,RIGHT_STRONG,RIGHT_SINGLE,RIGHT_DIRECT };
static int expectedTick=RIGHT_MOVE;
static void ResetEvent(HANDLE h){assert(h==99);}
static BOOL WriteFile(HANDLE h,BYTE *data,DWORD size,DWORD *moved,OVERLAPPED *ov){
    const BYTE reports[][64]={{0x82,1,1,248},{0x82,1,2,242},{0x82,0,1,248},
                              {0x82,1,2,252},{0x82,1,2,0},{0x82,1,1,2},{0x82,1,1,0}};
    assert(h==33 && ov->hEvent==99 && size==64);
    assert(!memcmp(data,reports[expectedTick],64));
    tickWrites++;
    *moved=64;lasterr=tickMode;
    return !tickMode;
}
static void CancelIoEx(HANDLE h,OVERLAPPED *ov){
    assert(h==33 && ov->hEvent==99);tickCancel++;
}
static BOOL GetOverlappedResult(HANDLE h,OVERLAPPED *ov,DWORD *moved,BOOL wait){
    assert(h==33 && ov->hEvent==99);
    if(wait)assert(tickCancel);
    *moved=64;lasterr=tickMode;
    return !tickMode;
}

static int available=1,nplug=0,nunplug=0,nsubmit=0;
void bus_close(Xbox *b) {
    if(b->device) nunplug++;
    *b=(Xbox){0};
}
DWORD bus_tick(Xbox *b,PadReport v,ULONGLONG t) {
    (void)t;
    if(!available) {b->step=BUS_FIND;return 1168;}
    if(!b->device) {nplug++;b->device=12;}
    b->last=v;b->player=3;b->step=BUS_LIVE;b->sent=true;
    nsubmit++;return 0;
}

static uintptr_t testFocus=5;
static int typed[32],nTyped;
static uintptr_t keyboard_target(void){return testFocus;}
static bool menuVisible;
static int quickSent;
static QuickAction lastQuick;
static bool presented(QuickView v,ULONGLONG now){
    (void)now;
    return menuVisible==v.open;
}
static bool record_quick(QuickAction a){
    lastQuick=a;quickSent++;
    return true;
}
#define send_quick(reader,action) record_quick(action)
static bool record_keys(KeyOutput keys){
    if(keys.code){assert(nTyped<32);typed[nTyped++]=keys.code;}
    return true;
}
#define send_keys(reader,keys) record_keys(keys)
#include "reader.inc"

static Prefs p={.cfg={.speed=100,.scroll=100},.pressPulse=CLICK_CLEAR};
static void ticks(void){
    Reader r={0};r.owner.slot=2;
    Slot *s=&r.slot[2];s->handle=33;
    pad_tick(s,&r.info,0,true,CLICK_NONE,false,false);assert(!tickWrites);
    s->tick.hEvent=99;
    pad_tick(s,&r.info,0,true,CLICK_NONE,false,false);
    pad_tick(s,&r.info,10,true,CLICK_NONE,false,false);
    pad_tick(s,&r.info,11,false,CLICK_NONE,false,false);
    assert(tickWrites==1 && r.info.ticks==1);
    expectedTick=RIGHT_CLICK;
    pad_tick(s,&r.info,12,true,CLICK_SOFT,true,false);
    pad_tick(s,&r.info,13,false,CLICK_SOFT,false,false);
    pad_tick(s,&r.info,40,true,CLICK_NONE,false,false);
    assert(tickWrites==2 && r.info.ticks==2);
    expectedTick=RIGHT_MOVE;
    tickMode=ERROR_IO_PENDING;
    pad_tick(s,&r.info,65,true,CLICK_NONE,false,false);
    tickMode=ERROR_IO_INCOMPLETE;
    pad_tick(s,&r.info,90,true,CLICK_NONE,false,false);
    assert(s->tickPending && tickWrites==3);
    tickMode=0;
    pad_tick(s,&r.info,91,false,CLICK_NONE,false,false);
    assert(!s->tickPending && r.info.ticks==3);
    tickMode=5;
    pad_tick(s,&r.info,100,true,CLICK_NONE,false,false);
    pad_tick(s,&r.info,1050,true,CLICK_SOFT,false,false);
    pad_tick(s,&r.info,1099,false,CLICK_NONE,true,false);
    assert(tickWrites==4 && r.info.tickError==5);
    tickMode=ERROR_IO_PENDING;
    pad_tick(s,&r.info,1100,true,CLICK_NONE,false,false);
    release_owner(&r);
    assert(tickCancel==1 && !s->tickPending);
    expectedTick=LEFT_SCROLL;
    pad_tick(s,&r.info,1200,false,CLICK_NONE,true,false);
    assert(s->tickPending && tickWrites==6 && r.info.scrollTicks==0);
    tickMode=ERROR_IO_INCOMPLETE;
    pad_tick(s,&r.info,1220,true,CLICK_SOFT,false,false);
    assert(s->tickPending && tickWrites==6 && s->tickData[1]==0);
    tickMode=0;
    expectedTick=RIGHT_MOVE;
    pad_tick(s,&r.info,1230,true,CLICK_NONE,true,false);
    assert(!s->tickPending && tickWrites==7 && r.info.scrollTicks==1 && r.info.ticks==4);
    pad_tick(s,&r.info,1231,false,CLICK_NONE,true,false);
    assert(tickWrites==7);
    expectedTick=LEFT_SCROLL;
    pad_tick(s,&r.info,1250,true,CLICK_NONE,true,false);
    assert(tickWrites==8 && r.info.scrollTicks==2 && !r.info.tickError);
    puts("PASS: trackpad tick rate, busy writes, recovery and cancellation (simulated).");
}
static void sample_input(Reader *r,int id,int now,unsigned int b,int x,int y,int lt,int rt){
    BYTE *data=r->slot[id].data;
    memset(data,0,64); data[0]=0x42;
    data[2]=b;data[3]=b>>8;data[4]=b>>16;data[5]=b>>24;
    data[6]=lt;data[7]=lt>>8;data[8]=rt;data[9]=rt>>8;
    data[24]=x;data[25]=x>>8;data[20]=y;data[21]=y>>8;
    nowTick=now;process(r,id,54,p,now);
}
static void input(Reader *r,int id,int now,unsigned int b,int x,int y){
    sample_input(r,id,now,b,x,y,0,0);
}
static void quick_release(void){
    for(int test=0;test<3;test++) {
        Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
        Slot *s=&r.slot[2];
        s->handle=33;s->feature=64;s->pid=PUCK;
        int start=nSent,q=quickSent;
        input(&r,2,10,0,0,0);
        input(&r,2,60,0,0,0);
        for(int ms=100;ms<=700;ms+=100) input(&r,2,ms,REAR_L5,0,0);
        assert(r.info.quick.open);
        menuVisible=true;
        input(&r,2,750,1u<<10,0,0);
        input(&r,2,800,test==2?1u<<11:1u<<12,0,0);
        input(&r,2,850,0,0,0);
        int held=test?1:2; /* B to close, or A on switch/capture */
        input(&r,2,900,held,0,0);
        assert(!r.info.quick.open);
        if(test==2) {
            assert(r.quick.capturing && quickSent==q);
            input(&r,2,940,held,0,0);
            assert(quickSent==q);
            menuVisible=false;
            input(&r,2,960,held,0,0);
            input(&r,2,1020,held,0,0);
        }
        assert(!r.quick.capturing && quickSent==q+(test!=0));
        if(test) assert(lastQuick==(test==1?QUICK_SWITCH:QUICK_CAPTURE));
        input(&r,2,1050,held,0,0);
        sample_input(&r,2,1100,held,0,0,32767,0);
        input(&r,2,1120,held|3,0,0);
        input(&r,2,1150,2,0,0);
        input(&r,2,1200,0,0,0);
        assert(nSent==start && !r.buttons && !r.waitMenuRelease);
        input(&r,2,1210,1,0,0);
        input(&r,2,1220,0,0,0);
        assert(nSent==start+2 && !r.buttons);
        release_owner(&r);
    }
    puts("PASS: B, Alt+Tab and capture wait for button and trigger release before mouse input (simulated).");
}
static void quick_menu(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];
    s->handle=33;s->feature=64;s->pid=PUCK;s->tick.hEvent=99;
    int start=nSent,k=nTyped,t=tickWrites;
    expectedTick=RIGHT_CLICK;
    input(&r,2,10,0,0,0);
    input(&r,2,60,0,0,0);
    for(int ms=100;ms<=700;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(r.info.quick.open && r.info.quick.index==4 && tickWrites==t+1);
    input(&r,2,720,1,0,0); /* nothing painted yet */
    assert(!quickSent && !r.info.keys.open);
    menuVisible=true;
    input(&r,2,740,0,0,0);
    input(&r,2,760,1u<<13,0,0);
    assert(r.info.quick.index==1 && tickWrites==t+2);
    input(&r,2,790,0,0,0);
    input(&r,2,810,1,0,0);
    input(&r,2,890,1,0,0);
    assert(lastQuick==QUICK_PLAY && quickSent==1 && r.info.quick.open);
    p.noTicks=true;
    input(&r,2,920,1u<<10,0,0);
    input(&r,2,940,0,0,0);
    input(&r,2,960,1,0,0);
    assert(!r.info.quick.open && r.info.keys.open && tickWrites==t+3);
    input(&r,2,980,1,0,0);
    input(&r,2,1000,0,0,0);
    assert(nTyped==k);
    input(&r,2,1020,1,0,0);
    assert(nTyped==k+1 && typed[k]=='g');
    for(int ms=1100;ms<=1700;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(!r.info.quick.open && r.info.keys.open);
    input(&r,2,1720,2,0,0);
    input(&r,2,1750,0,0,0);
    for(int ms=1800;ms<=2400;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(r.info.quick.open && !r.info.keys.open && tickWrites==t+3);
    input(&r,2,2440,8,0,0);
    assert(r.info.quick.confirm);
    input(&r,2,2460,0,0,0);
    testFocus++;
    input(&r,2,2500,1,0,0);
    input(&r,2,2520,1,0,0);
    assert(!r.info.quick.open && !r.info.keys.open && nSent==start && quickSent==1);
    input(&r,2,2540,0,0,0);
    for(int ms=2600;ms<=3200;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(r.info.quick.open);
    change_mode(&r,true);
    assert(!r.info.quick.open && !r.target);
    change_mode(&r,false);
    input(&r,2,3300,0,0,0);
    for(int ms=3400;ms<=4000;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(r.info.quick.open);
    release_owner(&r);
    assert(!r.info.quick.open && !r.target && !r.quick.capturing);
    r.steamObserver=true;
    input(&r,2,4100,0,0,0);
    for(int ms=4200;ms<=5000;ms+=100) input(&r,2,ms,REAR_L5,0,0);
    assert(!r.info.quick.open && nSent==start && quickSent==1);
    release_owner(&r);p.noTicks=false;
    puts("PASS: quick menu, paint guard, haptic opt-out, keyboard handoff, focus, Xbox and Steam (simulated).");
}
static void right_press_feedback(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];
    s->handle=33;s->feature=64;s->pid=PUCK;s->tick.hEvent=99;
    input(&r,2,10,0,0,0);
    input(&r,2,65,PAD_R,0,0);
    int t=100;
    const int report[]={RIGHT_CLICK,RIGHT_CLEAR,RIGHT_STRONG};
    for(int k=0;k<3;k++){
        p.pressPulse=(ClickPulse)(CLICK_SOFT+k);
        expectedTick=report[k];
        int start=tickWrites,events=nSent;
        input(&r,2,t,PAD_R|PRESS_R,0,0);
        input(&r,2,t+80,PAD_R|PRESS_R,100,0);
        assert(tickWrites==start+1 && nSent==events+1 && r.buttons==LMB);
        expectedTick=RIGHT_CLICK;
        input(&r,2,t+160,PAD_R,0,0);
        assert(tickWrites==start+2 && nSent==events+2 && !r.buttons);
        t+=240;
    }
    int start=tickWrites;
    input(&r,2,t,PAD_R|PRESS_RT,0,0);
    input(&r,2,t+50,PAD_R,0,0);
    input(&r,2,t+100,PAD_R|1,0,0);
    input(&r,2,t+150,PAD_R,0,0);
    p.noTicks=true;
    input(&r,2,t+200,PAD_R|PRESS_R,0,0);
    input(&r,2,t+250,PAD_R,0,0);
    assert(!r.buttons && tickWrites==start && !r.info.scrollTicks && r.info.ticks==6);
    p.noTicks=false;p.pressPulse=CLICK_SINGLE;
    expectedTick=RIGHT_SINGLE;
    int before=nSent;
    t+=350;
    input(&r,2,t-4,PAD_R,0,0);
    input(&r,2,t,PAD_R|PRESS_R,0,0);
    input(&r,2,t+80,PAD_R|PRESS_R,4100,0);
    input(&r,2,t+100,PAD_R|PRESS_R,5500,0);
    assert(r.buttons==LMB && nSent==before+2 && sent[nSent-1].mi.dx>0);
    input(&r,2,t+150,PAD_R,5500,0);
    input(&r,2,t+170,PAD_R,7000,0);
    assert(!r.buttons && tickWrites==start+1);
    expectedTick=RIGHT_MOVE;
    input(&r,2,t+220,PAD_R,8500,0);
    assert(tickWrites==start+2);
    expectedTick=RIGHT_SINGLE;
    input(&r,2,t+230,PAD_R|PRESS_R,8500,0);
    input(&r,2,t+275,0,0,0);
    assert(!r.buttons && tickWrites==start+3);
    p.pressPulse=CLICK_CLEAR;
    release_owner(&r);
    puts("PASS: three press gains, single pulse with quiet release, drag, hold, RT/A and opt-out (simulated).");
}
static void direct_feedback(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];
    s->handle=33;s->feature=64;s->pid=PUCK;s->tick.hEvent=99;
    p.cfg.directRight=true;
    p.pressPulse=CLICK_SINGLE; /* saved classic option must be ignored */
    int start=tickWrites;
    expectedTick=RIGHT_DIRECT;
    input(&r,2,0,0,0,0); /* 45 ms activation guard */
    for(int t=48;t<96;t+=4) input(&r,2,t,PAD_R,0,0);
    input(&r,2,96,PAD_R,3500,0);
    input(&r,2,100,PAD_R,7000,0);
    assert(tickWrites==start+1);
    expectedTick=RIGHT_STRONG;
    for(int t=104;t<=112;t+=4) input(&r,2,t,PAD_R|PRESS_R,7000,0);
    assert(r.buttons==LMB && tickWrites==start+2);
    for(int t=116;t<=132;t+=4) input(&r,2,t,PAD_R,7000,0);
    assert(!r.buttons && tickWrites==start+3);
    for(int t=136;t<=292;t+=4) input(&r,2,t,PAD_R,7000-(t-136)*100,0);
    assert(tickWrites==start+3);
    sample_input(&r,2,296,0,0,0,0,32767);
    assert(r.buttons==LMB && tickWrites==start+3);
    input(&r,2,300,0,0,0);
    assert(!r.buttons && tickWrites==start+3);
    expectedTick=LEFT_SCROLL;
    input(&r,2,304,PAD_L,0,0);
    input(&r,2,308,PAD_L,0,900);
    assert(tickWrites==start+4 && r.info.scrollTicks==1);
    p.noTicks=true;
    for(int t=312;t<348;t+=4) input(&r,2,t,PAD_R|PRESS_R,0,0);
    assert(tickWrites==start+4 && r.buttons==LMB);
    release_owner(&r);
    p.cfg.directRight=false;p.noTicks=false;p.pressPulse=CLICK_CLEAR;
    puts("PASS: direct right tick, equal click edges, release quiet period, RT, left tick and opt-out (simulated).");
}
static void battery_owner(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];
    s->handle=33;s->feature=64;s->pid=PUCK;
    unsigned char report[54]={0x43,1,74};
    memcpy(r.slot[1].data,report,sizeof report);
    process(&r,1,54,p,1);
    assert(!r.info.battery.state && r.owner.slot==-1);
    input(&r,2,10,0,0,0);
    input(&r,2,70,0,0,0);
    process(&r,1,54,p,75);
    assert(!r.info.battery.state && r.owner.slot==2);
    int before=nSent;
    memcpy(s->data,report,sizeof report);
    process(&r,2,54,p,80);
    assert(r.info.battery.percent==74 && r.info.battery.state==ON_BATTERY);
    assert(r.owner.last==70 && nSent==before && r.info.frames==2);
    s->data[2]=255;process(&r,2,54,p,90);
    assert(r.info.battery.percent==74 && r.batteryUntil==80+BATTERY_MS);
    change_mode(&r,true);
    s->data[1]=2;s->data[2]=75;process(&r,2,54,p,100);
    assert(r.info.battery.percent==75 && r.info.battery.state==CHARGING);
    change_mode(&r,false);
    for(int t=200;t<100+BATTERY_MS;t+=100) input(&r,2,t,0,0,0);
    assert(r.info.battery.percent==75);
    input(&r,2,100+BATTERY_MS,0,0,0);
    assert(!r.info.battery.state);
    memcpy(s->data,report,sizeof report);
    process(&r,2,54,p,110+BATTERY_MS);
    s->data[0]=0x79;s->data[1]=1;process(&r,2,2,p,115+BATTERY_MS);
    assert(!r.info.battery.state && !r.batteryUntil && r.owner.slot==-1);
    r.steamObserver=true;
    int sets=nSet,writes=tickWrites;
    input(&r,2,120+BATTERY_MS,1,0,0);
    input(&r,2,200+BATTERY_MS,1|PAD_R,10000,0);
    memcpy(s->data,report,sizeof report);
    process(&r,2,54,p,210+BATTERY_MS);
    assert(!r.ready && !r.buttons && nSent==before && nSet==sets && tickWrites==writes);
    assert(r.info.battery.percent==74 && r.info.pid==PUCK && !r.bus.device);
    release_owner(&r);
    puts("PASS: Steam observer reports level without control, input or feature writes (simulated).");
    puts("PASS: battery channel ownership, stale deadline, Xbox, watchdog and disconnect (simulated).");
}
static void keyboard_navigation(void){
    KeyBoard k={0};
    for(int ru=0;ru<2;ru++) for(int sh=0;sh<2;sh++) {
        KeyView v={.shift=sh!=0,.ru=ru!=0};
        for(int row=0;row<KEY_ROWS;row++) {
            assert(key_edge(row,0)==0 && key_edge(row,key_columns(row))==KEY_UNITS);
            for(int col=0;col<key_columns(row);col++){
                assert(key_edge(row,col+1)>key_edge(row,col));
                assert(key_value(v,row,col)>0);
            }
        }
    }
    #define TAP(b,t) keys_step(&k,(Sample){.buttons=(b)},(t))
    TAP(0,0);TAP(4,4);TAP(0,8);
    assert(TAP(1,12).code=='g');
    TAP(1u<<10,20);TAP(0,24);TAP(1u<<10,30);
    assert(k.view.row==4 && TAP(1,34).code==KEY_SPACE);
    TAP(1u<<13,38);TAP(0,42);TAP(1u<<13,46);
    assert(TAP(1,50).code=='g');
    TAP(SHOULDER_R,54);
    assert(TAP(1,58).code==0x43f);
    TAP(PRESS_LT,62);
    assert(TAP(1,66).code==0x41f);
    TAP(1u<<11,70);TAP(1u<<11,410);assert(k.view.col==6);
    TAP(1u<<11,420);assert(k.view.col==7);
    TAP(1u<<11,510);assert(k.view.col==8);
    assert(TAP(4,520).code==KEY_ERASE && TAP(4,980).code==0);
    assert(TAP(4,1000).code==KEY_ERASE);
    assert(TAP(PRESS_RT,1010).code==KEY_ENTER && TAP(PRESS_RT,1020).code==0);
    assert(TAP(2,1030).consumes && !k.view.open);
    #undef TAP
    puts("PASS: all keyboard rows, vertical anchor, repeats, English, Russian, Shift, Enter and close (simulated).");
}
static void keyboard_test(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];s->handle=33;s->feature=64;s->pid=PUCK;
    int start=nSent;
    input(&r,2,0,0,0,0);
    input(&r,2,60,4,0,0);
    assert(!r.info.keys.open); /* X held on reconnect */
    input(&r,2,70,0,0,0);
    input(&r,2,80,4,0,0);
    input(&r,2,90,4,0,0);
    assert(r.info.keys.open && !nTyped && !r.info.keys.ru);
    input(&r,2,100,0,0,0);
    input(&r,2,104,PAD_L|PRESS_L|PAD_R|PRESS_R,0,18000);
    input(&r,2,108,PAD_L|PRESS_L|PAD_R|PRESS_R,32000,100);
    assert(!nTyped && nSent==start);
    input(&r,2,110,1,0,0);
    input(&r,2,114,1u<<11,0,0);
    input(&r,2,118,1,0,0);
    assert(nTyped==2 && typed[0]=='g' && typed[1]=='h');
    input(&r,2,122,0,0,0); input(&r,2,126,0,0,0);
    input(&r,2,130,4,0,0); input(&r,2,140,4,0,0);
    input(&r,2,150,8,0,0);
    sample_input(&r,2,160,0,0,0,0,15000);
    sample_input(&r,2,170,PRESS_RT,0,0,0,32767);
    assert(nTyped==5 && typed[2]==KEY_ERASE && typed[3]==KEY_SPACE && typed[4]==KEY_ENTER);
    input(&r,2,180,SHOULDER_R,0,0);
    assert(r.info.keys.ru);
    input(&r,2,190,2,0,0);input(&r,2,194,2,0,0);input(&r,2,198,0,0,0);
    assert(!r.info.keys.open && nSent==start && !r.buttons);
    input(&r,2,202,4,0,0);
    assert(r.info.keys.open && !r.info.keys.ru);
    input(&r,2,206,0,0,0);testFocus++;
    input(&r,2,210,PRESS_RT,0,0);
    assert(!r.info.keys.open && nTyped==5 && nSent==start);
    release_owner(&r);
    puts("PASS: D-pad, A, X/Y/RT/B, reconnect, focus guard, no mouse bleed (simulated).");
}
static void left_feedback(void){
    Reader r={0};r.frequency=1;r.count=3;r.owner.slot=-1;
    Slot *s=&r.slot[2];
    s->handle=33;s->feature=64;s->pid=PUCK;s->tick.hEvent=99;
    int start=tickWrites;
    expectedTick=LEFT_SCROLL;
    p.noTicks=true;
    input(&r,2,10,0,0,0);
    input(&r,2,60,PAD_L,0,0);
    input(&r,2,80,PAD_L,0,900);
    assert(tickWrites==start+1 && r.info.scrollTicks==1 && !r.info.ticks);
    p.noScrollTicks=true;
    input(&r,2,100,PAD_L,0,1800);
    input(&r,2,120,PAD_L,0,9900);
    assert(tickWrites==start+1 && sent[nSent-1].mi.dwFlags==MOUSEEVENTF_WHEEL);
    p.noScrollTicks=false; p.readOnly=true;
    input(&r,2,140,PAD_L,0,13000);
    assert(tickWrites==start+1);
    p.readOnly=false;p.noTicks=false;
    input(&r,2,160,PAD_L,0,15000);
    assert(tickWrites==start+2 && r.info.scrollTicks==2);
    change_mode(&r,true);
    input(&r,2,180,PAD_L,0,18000);
    input(&r,2,200,PAD_L,0,22000);
    assert(tickWrites==start+2 && r.info.xbox);
    release_owner(&r);
    puts("PASS: left scroll feedback, separate opt-out, read-only and Xbox modes (simulated).");
}
static void trigger_resume(Reader *r){
    /* A real RT release after letting go of R5 first. The last two
       nonzero values used to reach XInput as 20 and 7. Check LT too. */
    const int release[]={32767,4340,2558,888,0};
    int t=9300;
    for(int left=0;left<2;left++){
        input(r,2,t+=4,REAR_R5,0,0);
        sample_input(r,2,t+=4,REAR_R5,0,0,left?32767:0,left?0:32767);
        assert(r->info.tempMouse && !r->bus.last.rt && !r->bus.last.lt);
        for(unsigned j=0;j<sizeof release/sizeof release[0];j++){
            int v=release[j];
            sample_input(r,2,t+=4,0,0,0,left?v:0,left?0:v);
            assert(!r->info.tempMouse && !r->buttons);
            assert(!r->bus.last.lt && !r->bus.last.rt);
        }
        /* Following analog input must retain the full low range. */
        sample_input(r,2,t+=4,0,0,0,888,2558);
        assert(r->bus.last.lt==7 && r->bus.last.rt==20);
        input(r,2,t+=4,0,0,0);
    }
    /* A small resting offset must not lock out other controls. */
    input(r,2,t+=4,REAR_R5,0,0);
    sample_input(r,2,t+=4,0,0,0,888,0);
    sample_input(r,2,t+=4,1,0,0,888,888);
    assert(r->bus.last.buttons==0x1000 && !r->bus.last.lt && r->bus.last.rt==7);
    sample_input(r,2,t+=4,0,0,0,32767,0);
    assert(r->bus.last.lt==255 && !r->bus.last.rt);
    input(r,2,t+=4,0,0,0);
}
int main(void){
    ticks();
    Reader r={0}; r.frequency=1;r.count=4;r.owner.slot=-1;
    for(int k=0;k<4;k++)r.slot[k]=(Slot){.handle=(k+1)*11,.mi=k+2,.feature=64,.pid=PUCK};
    assert(status(&r)==WAITING);
    r.slot[0].data[0]=0x7b;process(&r,0,13,p,8);
    assert(nSet==0 && r.owner.slot==-1);
    input(&r,2,10,1,0,0);
    assert(status(&r)==ACTIVE && r.owner.slot==2 && nSet==1);
    input(&r,0,20,2,0,0);assert(r.owner.slot==2 && nSet==1 && nSent==0);
    input(&r,2,60,1,0,0);assert(nSent==0);
    input(&r,2,64,PAD_L|PAD_R,0,0);assert(nSent==0);
    input(&r,2,68,PAD_L|PAD_R|1,1000,5800);assert(nSent==3);
    assert(sent[0].mi.dx==24&&sent[0].mi.dy==0&&sent[1].mi.dwFlags==MOUSEEVENTF_LEFTDOWN);
    assert(sent[2].mi.dwFlags==MOUSEEVENTF_WHEEL && sent[2].mi.mouseData==WHEEL_DELTA);
    input(&r,2,72,1,0,0);assert(nSent==3);
    r.slot[0].data[0]=0x79;r.slot[0].data[1]=1; process(&r,0,2,p,73);
    assert(nSent==3 && r.owner.slot==2);
    r.slot[2].data[0]=0x79;r.slot[2].data[1]=1; process(&r,2,2,p,74);
    assert(nSent==4 && sent[3].mi.dwFlags==MOUSEEVENTF_LEFTUP && status(&r)==WAITING && !r.buttons);
    writeEnabled=0;
    input(&r,0,80,0,0,0);input(&r,0,160,1,0,0);
    assert(nSet==2 && nSent==4 && status(&r)==FEATURE_ERR && r.info.featureError==5);
    writeEnabled=1;
    for(int ms=180;ms<1600;ms+=100) input(&r,0,ms,0,0,0);
    input(&r,0,1660,0,0,0);
    input(&r,0,1670,2,0,0); assert(nSet==3 && nSent==5 && r.buttons==RMB);
    valid=0;input(&r,0,1680,0,0,0);
    assert(status(&r)==INPUT_ERR && r.buttons==RMB && r.info.inputError==5);
    valid=1;input(&r,0,1950,0,0,0);input(&r,0,2190,0,0,0);
    assert(status(&r)==ACTIVE && !r.buttons && nSent==6 && sent[5].mi.dwFlags==MOUSEEVENTF_RIGHTUP);
    for(int ms=2200;ms<=4500;ms+=100) input(&r,0,ms,1,0,0);
    assert(nSet==4 && nSent==7 && r.buttons==LMB);
    if (expired(&r.owner,4951)) release_owner(&r);
    assert(status(&r)==WAITING && r.buttons==0 && nSent==8 && sent[7].mi.dwFlags==MOUSEEVENTF_LEFTUP);
    p.readOnly=true;
    input(&r,2,5000,0,0,0);input(&r,2,5060,0,0,0);input(&r,2,5070,1,0,0);
    assert(nSet==4 && nSent==9 && r.buttons==LMB);
    release_owner(&r);
    assert(nSent==10 && !r.buttons && sent[9].mi.dwFlags==MOUSEEVENTF_LEFTUP);
    p.readOnly=false;
    const unsigned pair=0x20080;
    input(&r,2,5140,0,0,0); input(&r,2,5200,0,0,0);
    for(int t=5300;t<=6900;t+=100) input(&r,2,t,pair,0,0);
    assert(r.info.xbox&&r.info.player==3&&nplug==1&&!nunplug&&r.info.xReady&&!r.info.tempMouse);
    input(&r,2,6910,1|PAD_R,0,0);
    input(&r,2,6920,1|PAD_R,3000,0);
    assert(nSent==10&&r.bus.last.buttons==0x1000&&nplug==1);
    input(&r,2,6930,REAR_R5,0,0);
    assert(r.info.tempMouse&&r.bus.last.buttons==0&&nplug==1&&!nunplug);
    input(&r,2,6940,REAR_R5|1|PAD_R,0,0);
    input(&r,2,6950,REAR_R5|1|PAD_R,1000,0);
    assert(nSent==12&&sent[10].mi.dwFlags==MOUSEEVENTF_LEFTDOWN&&sent[11].mi.dx==24);
    input(&r,2,6960,1,1000,0);
    assert(!r.info.tempMouse&&nSent==13&&sent[12].mi.dwFlags==MOUSEEVENTF_LEFTUP&&r.bus.last.buttons==0);
    input(&r,2,6970,0,0,0);
    input(&r,2,6980,2,0,0);
    assert(r.bus.last.buttons==0x2000&&nSent==13);
    for(int t=7000;t<=8400;t+=100) input(&r,2,t,pair,0,0);
    assert(!r.info.xbox&&!r.info.player&&nplug==1&&nunplug==1&&!r.info.xReady);
    input(&r,2,8450,0,0,0);input(&r,2,8460,2,0,0);
    assert(nSent==14&&r.buttons==RMB);
    available=0;change_mode(&r,true);
    assert(!r.buttons&&nSent==15);
    input(&r,2,8470,0,0,0);
    assert(!r.info.xbox&&r.info.busError==1168&&r.info.busStep==BUS_FIND);
    input(&r,2,8480,1,0,0);
    assert(nSent==15);
    input(&r,2,8500,0,0,0);
    input(&r,2,8510,1,0,0);
    assert(nSent==16&&r.buttons==LMB);
    available=1;change_mode(&r,true);input(&r,2,8520,1,0,0);
    assert(!r.buttons&&r.info.xbox&&nplug==2&&nunplug==1&&r.bus.last.buttons==0);
    input(&r,2,8530,0,0,0);input(&r,2,8540,4,0,0);
    assert(r.bus.last.buttons==0x4000);
    release_owner(&r);
    assert(!r.bus.device&&nunplug==2&&!r.info.xReady&&!r.info.player&&!r.info.pad.buttons&&r.info.xbox);
    input(&r,2,9000,0,0,0);input(&r,2,9100,0,0,0);
    assert(nplug==3&&r.info.xbox&&r.info.xReady);
    trigger_resume(&r);
    puts("PASS: R5 release with RT/LT held, residual values, independent low-range input.");
    writeEnabled=0;
    for(int t=9500;t<=11600;t+=100) input(&r,2,t,1,0,0);
    assert(!r.bus.device&&!r.info.xReady&&nunplug==3&&r.info.xbox&&status(&r)==FEATURE_ERR);
    puts("PASS: Xbox toggle, hot mouse, hold guards, driver unavailable, reconnect, failure cleanup (simulated).");
    puts("PASS: Puck slot selection, suppression, X/Y and wheel, disconnect, I/O denial, retry, watchdog and no-feature mode (mocked Win32).");
    writeEnabled=1;
    left_feedback();
    right_press_feedback();
    direct_feedback();
    battery_owner();
    keyboard_test();
    keyboard_navigation();
    quick_menu();
    quick_release();
    return 0;
}
