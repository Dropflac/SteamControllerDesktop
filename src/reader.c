/* Native, shared HID I/O. Only the worker thread touches device handles.
   UI and worker exchange small snapshots under an SRW lock. */
#include "xbus.h"
#include <hidsdi.h>
#include <setupapi.h>
#include <tlhelp32.h>
#include <powrprof.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SLOTS 12
typedef struct {
    HANDLE handle;
    OVERLAPPED ov,tick;
    BYTE data[MAX_REPORT],tickData[64];
    ULONGLONG nextTick,nextClick,resumeRight;
    int mi,pid;
    USHORT bytes,feature;
    bool pending,tickPending;
} Slot;
typedef struct {
    Slot slot[MAX_SLOTS];
    int count,buttons;
    Info info;
    Owner owner;
    Mapper mapper;
    KeyBoard keyboard;
    QuickMenu quick;
    uintptr_t target;
    ModeChord chord;
    Xbox bus;
    ULONGLONG refresh,inputRetry,activated,batteryUntil;
    bool ready,waitLT,waitRT,steamObserver,waitMenuRelease;
    double frequency;
} Reader;

static SRWLOCK guard=SRWLOCK_INIT;
static HANDLE wake,done,thread;
static Prefs requested;
static Info latest;
static bool restart;
static int modeCommand=-1;
static QuickView shownView;
static ULONGLONG shownAt;

void quick_view_shown(QuickView view) {
    AcquireSRWLockExclusive(&guard);
    shownView=view;shownAt=GetTickCount64();
    ReleaseSRWLockExclusive(&guard);
}
static bool presented(QuickView view,ULONGLONG now) {
    AcquireSRWLockShared(&guard);
    QuickView shown=shownView;
    ULONGLONG at=shownAt;
    ReleaseSRWLockShared(&guard);
    /* Reject stale selections or a sleep countdown that stopped painting.
       The UI can have acknowledged this frame just after HID arrival. */
    if(!at || now>at+300 || view.open!=shown.open) return false;
    if(!view.open) return true;
    return shown.index==view.index && shown.confirm==view.confirm &&
           shown.hold+20>=view.hold;
}

void select_mode(bool xbox) {
    AcquireSRWLockExclusive(&guard);
    modeCommand=xbox?1:0;
    ReleaseSRWLockExclusive(&guard);
    SetEvent(wake);
}

void set_prefs(Prefs p,bool reopen) {
    AcquireSRWLockExclusive(&guard);
    requested=p; restart|=reopen;
    ReleaseSRWLockExclusive(&guard);
    SetEvent(wake);
}
static Prefs fetch(bool *reopen,int *mode) {
    AcquireSRWLockExclusive(&guard);
    *mode=modeCommand; modeCommand=-1;
    Prefs p=requested; *reopen=restart; restart=false;
    ReleaseSRWLockExclusive(&guard);
    return p;
}
Info snapshot(void) {
    AcquireSRWLockShared(&guard);
    Info i=latest;
    ReleaseSRWLockShared(&guard);
    return i;
}
static void publish(Reader *r,State state) {
    r->info.state=state;
    r->info.held=r->buttons;
    AcquireSRWLockExclusive(&guard);
    latest=r->info;
    ReleaseSRWLockExclusive(&guard);
}
static bool default_desktop(void) {
    HDESK d=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if (!d) return false;
    wchar_t name[100]; DWORD bytes=0;
    BOOL ok=GetUserObjectInformationW(d,UOI_NAME,name,sizeof name,&bytes);
    CloseDesktop(d);
    return ok && !_wcsicmp(name,L"Default");
}
static int steam_running(void) {
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(h==INVALID_HANDLE_VALUE) return -1;
    DWORD current,other;
    int found=-1;
    PROCESSENTRY32W e={0}; e.dwSize=sizeof e;
    if (ProcessIdToSessionId(GetCurrentProcessId(),&current) && Process32FirstW(h,&e)) {
        found=0;
        do {
            if (!_wcsicmp(e.szExeFile,L"steam.exe") &&
                (!ProcessIdToSessionId(e.th32ProcessID,&other) || current==other)) {
                found=1; break;
            }
        } while (Process32NextW(h,&e));
    }
    CloseHandle(h);
    return found;
}
static uintptr_t keyboard_target(void) {
    return (uintptr_t)GetForegroundWindow();
}
static bool emit_keys(Reader *r,INPUT *input,UINT count) {
    SetLastError(0);
    if(keyboard_target()!=r->target) return false;
    UINT sent=SendInput(count,input,sizeof(INPUT));
    if(sent==count) return true;
    DWORD err=GetLastError();
    if(sent && sent<count) {
        /* Presses are followed by their releases in reverse order. */
        UINT first=sent<count/2?count-sent:sent;
        SendInput(count-first,input+first,sizeof(INPUT));
    }
    r->info.inputError=err?err:ERROR_ACCESS_DENIED;
    return false;
}
static bool send_keys(Reader *r,KeyOutput out) {
    if(!out.code) return true;
    if(!r->target || keyboard_target()!=r->target || !default_desktop() || steam_running()!=0) return false;
    INPUT input[4]={0};
    UINT count=2;
    input[0].type=INPUT_KEYBOARD;
    switch(out.code) {
        case KEY_SPACE:input[0].ki.wVk=VK_SPACE;break;
        case KEY_ERASE:input[0].ki.wVk=VK_BACK;break;
        case KEY_ENTER:input[0].ki.wVk=VK_RETURN;break;
        case KEY_TAB:input[0].ki.wVk=VK_TAB;break;
        case KEY_LEFT:case KEY_RIGHT:
            input[0].ki.wVk=out.code==KEY_LEFT?VK_LEFT:VK_RIGHT;
            input[0].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
            break;
        case KEY_PASTE:
            /* Only on explicit A over Paste. Never read the clipboard. */
            input[0].ki.wVk=VK_CONTROL;
            input[1].type=INPUT_KEYBOARD;input[1].ki.wVk='V';
            input[2]=input[1];input[2].ki.dwFlags=KEYEVENTF_KEYUP;
            count=4;break;
        default:
            if(out.code<1 || out.code>=KEY_SHIFT) return false;
            input[0].ki.dwFlags=KEYEVENTF_UNICODE;
            input[0].ki.wScan=(WORD)out.code;
    }
    input[count-1]=input[0];input[count-1].ki.dwFlags|=KEYEVENTF_KEYUP;
    return emit_keys(r,input,count);
}

/* A separate thread keeps its temporary impersonation token local to
   this one confirmed sleep request. The process token never changes. */
static DWORD WINAPI sleep_request(void *unused) {
    (void)unused;
    if(!ImpersonateSelf(SecurityImpersonation)) return GetLastError();
    DWORD error=0;
    HANDLE token;
    if(!OpenThreadToken(GetCurrentThread(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,TRUE,&token))
        error=GetLastError();
    else {
        TOKEN_PRIVILEGES p={.PrivilegeCount=1};
        p.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
        SetLastError(0);
        if(!LookupPrivilegeValueW(NULL,L"SeShutdownPrivilege",&p.Privileges[0].Luid) ||
           !AdjustTokenPrivileges(token,FALSE,&p,0,NULL,NULL) || GetLastError()!=ERROR_SUCCESS)
            error=GetLastError();
        else if(!SetSuspendState(FALSE,FALSE,FALSE)) {
            error=GetLastError();
            if(!error) error=ERROR_NOT_SUPPORTED;
        }
        CloseHandle(token);
    }
    if(!RevertToSelf()) error=GetLastError();
    return error;
}

static bool send_quick(Reader *r,QuickAction action) {
    if(!r->target || !default_desktop() || steam_running()!=0 || keyboard_target()!=r->target)
        return false;
    if(action==QUICK_SLEEP) {
        DWORD error=0;
        HANDLE h=CreateThread(NULL,0,sleep_request,NULL,0,NULL);
        if(!h) error=GetLastError();
        else {
            if(WaitForSingleObject(h,INFINITE)!=WAIT_OBJECT_0 || !GetExitCodeThread(h,&error))
                error=GetLastError();
            CloseHandle(h);
        }
        if(!error) return true;
        r->info.sleepFailures++;r->info.inputError=error;
        return false;
    }
    /* Never fold a user's held modifiers into a command or release them. */
    if((GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_MENU)|GetAsyncKeyState(VK_SHIFT)|
        GetAsyncKeyState(VK_LWIN)|GetAsyncKeyState(VK_RWIN)) & 0x8000) return false;
    WORD keys[3]={0};
    UINT n=1;
    switch(action) {
        case QUICK_QUIETER:keys[0]=VK_VOLUME_DOWN;break;
        case QUICK_LOUDER:keys[0]=VK_VOLUME_UP;break;
        case QUICK_PLAY:keys[0]=VK_MEDIA_PLAY_PAUSE;break;
        case QUICK_PREVIOUS:keys[0]=VK_MEDIA_PREV_TRACK;break;
        case QUICK_NEXT:keys[0]=VK_MEDIA_NEXT_TRACK;break;
        case QUICK_SWITCH:keys[0]=VK_MENU;keys[1]=VK_TAB;n=2;break;
        case QUICK_DESKTOP:keys[0]=VK_LWIN;keys[1]='D';n=2;break;
        case QUICK_CAPTURE:keys[0]=VK_LWIN;keys[1]=VK_SHIFT;keys[2]='S';n=3;break;
        default:return false;
    }
    INPUT input[6]={0};
    for(UINT j=0;j<n;j++) {
        input[j].type=INPUT_KEYBOARD;
        input[j].ki.wVk=keys[j];
        if(n==1 || keys[j]==VK_LWIN) input[j].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
        input[2*n-j-1]=input[j];
        input[2*n-j-1].ki.dwFlags|=KEYEVENTF_KEYUP;
    }
    return emit_keys(r,input,2*n);
}
static bool send_mouse(Reader *r,DWORD flags,LONG x,LONG y,DWORD data) {
    INPUT in={0};
    in.type=INPUT_MOUSE;
    in.mi.dx=x; in.mi.dy=y; in.mi.mouseData=data; in.mi.dwFlags=flags;
    SetLastError(0);
    if(SendInput(1,&in,sizeof in)==1) return true;
    r->info.inputError=GetLastError();
    return false;
}
static bool buttons(Reader *r,int desired) {
    static const struct {int mask;DWORD down,up,data;} list[]={
        {LMB,MOUSEEVENTF_LEFTDOWN,MOUSEEVENTF_LEFTUP,0},
        {RMB,MOUSEEVENTF_RIGHTDOWN,MOUSEEVENTF_RIGHTUP,0},
        {MMB,MOUSEEVENTF_MIDDLEDOWN,MOUSEEVENTF_MIDDLEUP,0},
        {BACK_BTN,MOUSEEVENTF_XDOWN,MOUSEEVENTF_XUP,XBUTTON1},
        {NEXT_BTN,MOUSEEVENTF_XDOWN,MOUSEEVENTF_XUP,XBUTTON2}};
    bool ok=true;
    for (unsigned j=0;j<sizeof(list)/sizeof(list[0]);j++) {
        int mask=list[j].mask;
        if(!((desired^r->buttons)&mask)) continue;
        DWORD flag=(desired&mask)? list[j].down : list[j].up;
        if(send_mouse(r,flag,0,0,list[j].data)) r->buttons^=mask;
        else ok=false;
    }
    return ok;
}
static bool emit(Reader *r,Motion m) {
    if ((m.dx || m.dy) && !send_mouse(r,MOUSEEVENTF_MOVE,m.dx,m.dy,0)) return false;
    if (!buttons(r,m.held)) return false;
    return !m.wheel || send_mouse(r,MOUSEEVENTF_WHEEL,0,0,(DWORD)(m.wheel*WHEEL_DELTA));
}
static void tick_sent(const Slot *s,Info *i) {
    if(s->tickData[1]==0) i->scrollTicks++;
    else i->ticks++;
    i->tickError=0;
}
/* One finite Triton output, never a feature write. Keep its buffer and
   event independent of the pending HID read. Drop ticks under load. */
static void pad_tick(Slot *s,Info *i,ULONGLONG now,bool move,ClickPulse click,bool scroll,bool direct) {
    if(!s->tick.hEvent) return;
    DWORD moved=0;
    if(s->tickPending) {
        BOOL ok=GetOverlappedResult(s->handle,&s->tick,&moved,0);
        DWORD err=ok?0:GetLastError();
        if(err==ERROR_IO_INCOMPLETE) return;
        s->tickPending=false;
        if(!ok || moved!=sizeof s->tickData) {
            i->tickError=err?err:ERROR_BAD_LENGTH;
            s->nextClick=s->nextTick=now+1000;
            return;
        }
        tick_sent(s,i);
    }
    if(click) {
        if(now<s->nextClick) return;
        /* Direct edges are already confirmed over multiple HID reports.
           A short tap can release within the classic 24 ms interval. */
        s->nextClick=now+(direct?8:24);
        s->nextTick=now+(direct?16:48);
    } else {
        if((!move && !scroll) || now<s->nextTick) return;
        s->nextTick=now+16;
    }
    /* Triton uses actuator indices. Alternate simultaneous motion under
       the shared rate limit. A right click always has priority. */
    bool left=scroll && !click && (!move || s->tickData[1]==1);
    s->tickData[0]=0x82;s->tickData[1]=left?0:1;
    /* Single uses one accented native tick, without a second edge. */
    s->tickData[2]=click && click!=CLICK_SINGLE?2:1;
    int gain;
    switch(click) {
        case CLICK_SINGLE: gain=2;break;
        case CLICK_STRONG: gain=0;break;
        case CLICK_CLEAR: gain=-4;break;
        case CLICK_SOFT: gain=-14;break;
          default: gain=direct && !left?0:-8;break;
    }
    s->tickData[3]=(BYTE)gain;
    HANDLE ev=s->tick.hEvent;
    s->tick=(OVERLAPPED){0};s->tick.hEvent=ev;
    ResetEvent(ev);
    moved=0;
    if(WriteFile(s->handle,s->tickData,sizeof s->tickData,&moved,&s->tick)) {
        if(moved==sizeof s->tickData) { tick_sent(s,i);return; }
        i->tickError=ERROR_BAD_LENGTH;
    } else {
        DWORD err=GetLastError();
        if(err==ERROR_IO_PENDING) {s->tickPending=true;return;}
        i->tickError=err;
    }
    s->nextClick=s->nextTick=now+1000;
}
static void detach(Reader *r) {
    bus_close(&r->bus);
    r->info.pad=(PadReport){0};
    r->info.xReady=r->info.tempMouse=false;
    r->info.player=0;
    r->info.neutral=true;
    if(!r->info.busError) r->info.busStep=BUS_IDLE;
}
static void reset_keys(Reader *r) {
    r->target=0;
    r->keyboard=(KeyBoard){0};
    r->info.keys=(KeyView){0};
    r->quick=(QuickMenu){0};
    r->info.quick=(QuickView){0};
}
static bool quick_input(Reader *r,Slot *s,Sample sample,ULONGLONG now,Prefs p) {
    Info *i=&r->info;
    bool active=i->quick.open || r->quick.capturing;
    QuickOutput out=quick_step(&r->quick,sample,now,active && presented(i->quick,now));
    if(!out.consumes) return false;
    if(!active) {
        r->target=keyboard_target();
        r->waitMenuRelease=true;
        r->keyboard=(KeyBoard){0};
        r->mapper=(Mapper){0};
        if(!r->target || !buttons(r,0)) {
            reset_keys(r);r->inputRetry=now+250;return true;
        }
    }
    i->quick=r->quick.view;
    if(out.action==QUICK_KEYBOARD) {
        keys_open(&r->keyboard);
        i->keys=r->keyboard.view;
    } else if(out.action && !send_quick(r,out.action)) {
        reset_keys(r);r->inputRetry=now+500;return true;
    } else if(!i->quick.open && !r->quick.capturing) reset_keys(r);
    pad_tick(s,i,now,false,out.tick && !p.noTicks?CLICK_SOFT:CLICK_NONE,false,false);
    return true;
}
static void change_mode(Reader *r,bool xbox) {
    r->info.busError=0;
    if(xbox!=r->info.xbox) {
        reset_keys(r);
        r->waitMenuRelease=false;
        buttons(r,0);
        r->mapper=(Mapper){0};
        r->inputRetry=0;
        detach(r);
        r->info.xbox=xbox;
    } else if(!xbox) r->info.busStep=BUS_IDLE;
}
static void release_owner(Reader *r) {
    reset_keys(r);
    r->waitMenuRelease=false;
    if(r->owner.slot>=0) {
        Slot *s=&r->slot[r->owner.slot];
        if(s->tickPending) {
            DWORD ignored;
            CancelIoEx(s->handle,&s->tick);
            GetOverlappedResult(s->handle,&s->tick,&ignored,1);
            s->tickPending=false;
        }
    }
    detach(r);
    r->chord=(ModeChord){.latched=true};
    buttons(r,0);
    r->mapper=(Mapper){0};
    r->owner=(Owner){-1,0};
    r->info.battery=(Battery){0};
    r->batteryUntil=0;
    r->ready=false;
    r->refresh=r->activated=r->inputRetry=0;
    r->info.padR=r->info.padL=r->info.stick=false;
    r->info.pid=r->info.id=r->info.bytes=r->info.featureBytes=0;
    r->info.mi=-1;
}
static void close_all(Reader *r) {
    release_owner(r);
    for(int i=0;i<r->count;i++) {
        Slot *s=&r->slot[i];
        if(s->pending) {
            DWORD ignored;
            CancelIoEx(s->handle,&s->ov);
            GetOverlappedResult(s->handle,&s->ov,&ignored,TRUE);
        }
        CloseHandle(s->handle);
        CloseHandle(s->ov.hEvent);
        if(s->tick.hEvent) CloseHandle(s->tick.hEvent);
        *s=(Slot){0};
    }
    r->count=0;
    r->info.channels=r->info.puckChannels=r->info.vendorCount=0;
}
static bool arm(Slot *s) {
    HANDLE ev=s->ov.hEvent;
    ZeroMemory(&s->ov,sizeof s->ov);
    s->ov.hEvent=ev;
    ResetEvent(ev);
    DWORD n=0;
    BOOL ok=ReadFile(s->handle,s->data,s->bytes,&n,&s->ov);
    if(!ok && GetLastError()!=ERROR_IO_PENDING) return false;
    s->pending=true;
    if(ok) SetEvent(ev);
    return true;
}
static int interface_number(const wchar_t *path) {
    for(const wchar_t *p=path;*p;p++) {
        if(!_wcsnicmp(p,L"&mi_",4)) {
            wchar_t *end;
            long mi=wcstol(p+4,&end,16);
            return (end==p+6 && mi>=0 && mi<256) ? (int)mi : -2;
        }
    }
    return -1;
}
static bool identify(HANDLE h,HIDD_ATTRIBUTES *a,HIDP_CAPS *c) {
    PHIDP_PREPARSED_DATA pp;
    a->Size=sizeof *a;
    if(!HidD_GetAttributes(h,a) || !supported(a->VendorID,a->ProductID)) return false;
    if(!HidD_GetPreparsedData(h,&pp)) return false;
    NTSTATUS st=HidP_GetCaps(pp,c);
    HidD_FreePreparsedData(pp);
    return st==HIDP_STATUS_SUCCESS;
}
static void try_path(Reader *r,const wchar_t *path,bool readOnly) {
    if (r->count==MAX_SLOTS) return;
    DWORD shared=FILE_SHARE_READ|FILE_SHARE_WRITE;
    HANDLE probe=CreateFileW(path,0,shared,NULL,OPEN_EXISTING,0,NULL);
    if(probe==INVALID_HANDLE_VALUE) return;
    HIDD_ATTRIBUTES a={0}; HIDP_CAPS c={0};
    bool valid=identify(probe,&a,&c);
    CloseHandle(probe);
    if(!valid) return;
    r->info.vendorCount++;
    int mi=interface_number(path);
    if(!matches(a.VendorID,a.ProductID,c.UsagePage,c.Usage,mi,c.InputReportByteLength)) return;
    DWORD rights=readOnly ? GENERIC_READ : (GENERIC_READ|GENERIC_WRITE);
    HANDLE h=CreateFileW(path,rights,shared,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
    if(h==INVALID_HANDLE_VALUE) {
        r->info.openError=GetLastError();
        return;
    }
    /* Recheck the new handle in case of removal and reenumeration. */
    if (!identify(h,&a,&c) ||
        !matches(a.VendorID,a.ProductID,c.UsagePage,c.Usage,mi,c.InputReportByteLength)) {
        CloseHandle(h); return;
    }
    Slot *s=&r->slot[r->count];
    *s=(Slot){.handle=h,.pid=a.ProductID,.mi=mi,
        .bytes=c.InputReportByteLength,.feature=c.FeatureReportByteLength};
    s->ov.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!s->ov.hEvent || !arm(s)) {
        r->info.openError=GetLastError();
        if(s->ov.hEvent) CloseHandle(s->ov.hEvent);
        CloseHandle(h); *s=(Slot){0};
        return;
    }
    if(!readOnly && s->pid==PUCK && c.OutputReportByteLength==sizeof s->tickData) {
        /* Zero-initialized slot, including Windows HID padding. */
        s->tick.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
        if(!s->tick.hEvent) r->info.tickError=GetLastError();
    }
    r->count++;
    r->info.channels++;
    if (s->pid==PUCK || s->pid==NEREID) r->info.puckChannels++;
}
static void discover(Reader *r,bool readOnly) {
    GUID g;
    HidD_GetHidGuid(&g);
    r->info.openError=0;
    HDEVINFO devices=SetupDiGetClassDevsW(&g,NULL,NULL,DIGCF_DEVICEINTERFACE|DIGCF_PRESENT);
    if(devices==INVALID_HANDLE_VALUE) {r->info.openError=GetLastError();return;}
    SP_DEVICE_INTERFACE_DATA iface={0}; iface.cbSize=sizeof iface;
    for(DWORD i=0;SetupDiEnumDeviceInterfaces(devices,NULL,&g,i,&iface);i++) {
        DWORD n=0;
        SetupDiGetDeviceInterfaceDetailW(devices,&iface,NULL,0,&n,NULL);
        if(n<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || n>65536) continue;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W d=malloc(n);
        if(!d) break;
        d->cbSize=sizeof *d;
        if(SetupDiGetDeviceInterfaceDetailW(devices,&iface,d,n,NULL,NULL))
            try_path(r,d->DevicePath,readOnly);
        free(d);
    }
    SetupDiDestroyDeviceInfoList(devices);
}
static bool suppress(Slot *s,Info *info) {
    BYTE feature[MAX_REPORT];
    if(!make_feature(feature,s->feature)) {
        info->featureError=ERROR_BAD_LENGTH;
        return false;
    }
    SetLastError(0);
    if(!HidD_SetFeature(s->handle,feature,s->feature)) {
        info->featureError=GetLastError();
        return false;
    }
    info->featureError=0;
    return true;
}

enum { RESUME_TOLERANCE=20 };

/* A trigger still returning from a mouse click may be inside the resting
   tolerance. Silence only that tail, until zero or a fresh squeeze. */
static uint8_t resume_trigger(uint8_t value,bool *waiting) {
    if(!value || value>RESUME_TOLERANCE) *waiting=false;
    return *waiting ? 0 : value;
}

static void process(Reader *r,int id,DWORD bytes,Prefs p,ULONGLONG now) {
    Slot *s=&r->slot[id];
    if(!bytes) return;
    r->info.packets++;
    r->info.lastId=s->data[0];
    if(lost_report(s->data,bytes)) {
        if(id==r->owner.slot) release_owner(r);
        return;
    }
    /* Status reports never claim a channel, refresh its watchdog or
       advance button, cursor or Xbox state. */
    if(s->data[0]==0x43) {
        if(id==r->owner.slot && decode_battery(s->data,bytes,&r->info.battery))
            r->batteryUntil=now+BATTERY_MS;
        return;
    }
    Sample sample;
    if(!decode(s->data,bytes,&sample) || !claim(&r->owner,id,now)) return;
    if(now>=r->batteryUntil) r->info.battery=(Battery){0};
    Info *i=&r->info;
    i->frames++; i->id=s->data[0]; i->pid=s->pid; i->mi=s->mi;
    i->bytes=(int)bytes; i->featureBytes=s->feature;
    /* No control or feature writes, input translation or Xbox device while
       Steam owns the controller. Only the read-only status stream survives. */
    if(r->steamObserver) return;
    i->padR=(sample.buttons&PAD_R)!=0; i->padL=(sample.buttons&PAD_L)!=0;
    i->stick=abs(sample.stickX)>5000 || abs(sample.stickY)>5000;
    if(!r->refresh || now>=r->refresh) {
        bool ok=p.readOnly || suppress(s,i);
        r->refresh=now+(ok?FEATURE_MS:1500);
        if(!ok || !r->ready) {
            buttons(r,0);
            detach(r);
            r->mapper=(Mapper){0};
            r->activated=now+45;
        }
        r->ready=ok;
        if(!ok) reset_keys(r);
    }
    if(!r->ready || now<r->activated) return;
    if(!p.readOnly && toggle_chord(&r->chord,sample.buttons,now))
        change_mode(r,!i->xbox);
    if(i->xbox) {
        /* R5 is a hold-to-use mouse layer. The virtual gamepad stays
           connected so games that only enumerate on launch retain it. */
        bool temp=(sample.buttons&REAR_R5)!=0;
        if(temp!=i->tempMouse) {
            buttons(r,0);
            r->mapper=(Mapper){0};
            r->inputRetry=0;
            i->tempMouse=temp;
            i->neutral=true;
        }
        if(!temp && r->buttons && !buttons(r,0)) {
            r->inputRetry=now+250;
        } else if(!temp) r->inputRetry=0;
        PadReport pad=map_gamepad(sample);
        if(i->neutral && !temp && !pad.buttons &&
           pad.lt<=RESUME_TOLERANCE && pad.rt<=RESUME_TOLERANCE) {
            r->waitLT=pad.lt!=0;
            r->waitRT=pad.rt!=0;
            i->neutral=false;
        }
        if(temp || i->neutral || r->inputRetry) pad=(PadReport){0};
        else {
            pad.lt=resume_trigger(pad.lt,&r->waitLT);
            pad.rt=resume_trigger(pad.rt,&r->waitRT);
        }
        DWORD error=bus_tick(&r->bus,pad,now);
        i->busStep=r->bus.step;
        if(error) {
            DWORD failed=r->bus.step;
            change_mode(r,false);
            i->busError=error;
            i->busStep=failed;
            return;
        }
        i->xReady=r->bus.sent;
        i->player=r->bus.player;
        i->pad=r->bus.last;
        if(!temp) return;
    }
    if(now<r->inputRetry) return;
    if (r->inputRetry) {
        if (!buttons(r,0)) { r->inputRetry=now+250;return; }
        r->inputRetry=0;
    }
    if(!i->xbox && !p.readOnly) {
        if((i->keys.open || i->quick.open || r->quick.capturing) && keyboard_target()!=r->target) {
            reset_keys(r);
            r->mapper=(Mapper){0};
            return;
        }
        if(!i->keys.open && !i->quick.open && !r->quick.capturing && r->waitMenuRelease) {
            /* The menu may dismiss while A/B or a trigger is still pressed.
               Do not turn a second overlapping button into a desktop click. */
            if((sample.buttons&(0xfffffu|PRESS_L|PRESS_R|PRESS_LT|PRESS_RT)) ||
               sample.lt>5000 || sample.rt>5000 ||
               ((sample.buttons&PAD_R) && sample.rightArea>=1800)) return;
            r->waitMenuRelease=false;
        }
        if(!i->keys.open && quick_input(r,s,sample,now,p)) return;
        KeyOutput keys=keys_step(&r->keyboard,sample,now);
        if(keys.consumes) {
            if(!i->keys.open) {
                r->target=keyboard_target();
                if(!buttons(r,0)) { reset_keys(r);r->inputRetry=now+250;return; }
                r->mapper=(Mapper){0};
            }
            i->keys=r->keyboard.view;
            if(!i->keys.open || !r->target) { reset_keys(r);return; }
            if(!send_keys(r,keys)) { reset_keys(r);r->inputRetry=now+500;return; }
            pad_tick(s,i,now,false,CLICK_NONE,false,false);
            return;
        }
    }
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    Motion o=map_sample(&r->mapper,sample,p.cfg,(double)ticks.QuadPart/r->frequency);
    if(!emit(r,o)) {
        buttons(r,0);
        r->mapper=(Mapper){0};
        r->inputRetry=now+500;
    } else if(!p.readOnly) {
        /* Both profiles use pad edges only, independent of RT/A. */
        ClickPulse pulse=CLICK_NONE;
        bool pressed=(sample.buttons&PRESS_R)!=0;
        bool direct=p.cfg.directRight;
        bool single=!direct && p.pressPulse==CLICK_SINGLE;
        if(o.click && !p.noTicks) {
            if(direct) pulse=CLICK_STRONG;
            else if(pressed) pulse=p.pressPulse;
            else if(!single) pulse=CLICK_SOFT;
            else s->resumeRight=now+64;
        }
        /* Don't let pressure shifts sound like a release in single mode.
           This only gates right-side texture, never drag or wheel input. */
        bool texture=!single || (!pressed && now>=s->resumeRight);
        pad_tick(s,i,now,texture && o.tick && !p.noTicks && (direct || o.dx || o.dy),pulse,
                 o.scrollTick && !p.noScrollTicks,direct);
    }
}
static State status(Reader *r) {
    if(r->count==0) return r->info.openError?NOACCESS:LOOKING;
    if(r->owner.slot<0) return WAITING;
    if(!r->ready) return FEATURE_ERR;
    return r->inputRetry ? INPUT_ERR : ACTIVE;
}
static DWORD WINAPI run_reader(void *unused) {
    (void)unused;
    Reader r={0};
    r.owner.slot=-1;
    r.info.mi=-1;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    r.frequency=(double)hz.QuadPart/1000.0;
    ULONGLONG scan=0,inspect=0,desktopCheck=0,report=0;
    int steam=-1; bool desktop=false;
    Prefs p={0};
    bool reload=true;
    for(;;) {
        ULONGLONG now=GetTickCount64();
        if (reload) {
            bool reopen;
            int mode;
            p=fetch(&reopen,&mode);
            if(p.readOnly) change_mode(&r,false);
            else if(mode>=0) change_mode(&r,mode!=0);
            reload=false;
            if(reopen) { close_all(&r); scan=0; }
            inspect=desktopCheck=report=0;
        }
        if(!p.paused && now>=desktopCheck) {
            desktop=default_desktop();desktopCheck=now+250;
        }
        if(!p.paused && desktop && now>=inspect) {
            steam=steam_running();inspect=now+650;
        }
        if(steam>0 && r.info.xbox) change_mode(&r,false);
        if (p.paused || !desktop || steam<0) {
            if(r.count || r.buttons) close_all(&r);
            publish(&r,p.paused?PAUSE:!desktop?LOCKED:steam>0?STEAM:PROBE_ERR);
            scan=report=0;
            HANDLE guards[]={done,wake};
            DWORD k=WaitForMultipleObjects(2,guards,FALSE,(p.paused && !r.buttons)?INFINITE:350);
            if(k==WAIT_OBJECT_0 || k==WAIT_FAILED) break;
            reload=k==WAIT_OBJECT_0+1;
            continue;
        }
        if(r.steamObserver!=(steam>0)) {
            close_all(&r);
            r.steamObserver=steam>0;
            scan=report=0;
        }
        if(expired(&r.owner,now)) {
            release_owner(&r); report=0;
            scan=now+1800;
        }
        if(r.owner.slot<0 && r.buttons) buttons(&r,0);
        /* Keep all receiver slots pending, including those with no radio link. */
        if(r.owner.slot<0 && now>=scan) {
            close_all(&r);
            discover(&r,p.readOnly || r.steamObserver);
            scan=now+(r.count?5200:2100);
            report=0;
        }
        if(now>=report) {
            publish(&r,r.steamObserver?STEAM:status(&r));
            report=now+(r.info.keys.open || r.info.quick.open?12:65);
        }
        HANDLE list[MAX_SLOTS+2]={done,wake};
        for(int i=0;i<r.count;i++) list[2+i]=r.slot[i].ov.hEvent;
        DWORD k=WaitForMultipleObjects((DWORD)r.count+2,list,FALSE,110);
        if(k==WAIT_OBJECT_0 || k==WAIT_FAILED) break;
        if(k==WAIT_OBJECT_0+1) {reload=true;continue;}
        if(k==WAIT_TIMEOUT) continue;
        int id=(int)(k-WAIT_OBJECT_0)-2;
        if(id<0 || id>=r.count) break;
        Slot *s=&r.slot[id];
        DWORD n=0;
        BOOL ok=GetOverlappedResult(s->handle,&s->ov,&n,FALSE);
        if(!ok && GetLastError()==ERROR_IO_INCOMPLETE) continue;
        s->pending=false;
        if(ok && n>0) {
            ULONGLONG arrived=GetTickCount64();
            if(expired(&r.owner,arrived)) release_owner(&r);
            process(&r,id,n,p,arrived);
            if(arm(s)) continue;
        }
        r.info.readError=GetLastError();
        close_all(&r); report=0;
        scan=GetTickCount64()+350;
    }
    close_all(&r);
    return 0;
}
bool start_reader(Prefs prefs) {
    requested=prefs;
    done=CreateEventW(NULL,TRUE,FALSE,NULL);
    wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    if(done && wake) thread=CreateThread(NULL,0,run_reader,NULL,0,NULL);
    if(!thread) {
        if(done) CloseHandle(done);
        if(wake) CloseHandle(wake);
        return false;
    }
    return true;
}
void stop_reader(void) {
    if (!thread) return;
    SetEvent(done);
    if(WaitForSingleObject(thread,1800)==WAIT_OBJECT_0) {
        CloseHandle(thread); CloseHandle(done); CloseHandle(wake);
    }
    thread=NULL;
}
