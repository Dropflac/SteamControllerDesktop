/* Steam Controller Desktop. Keep the legacy mutex, class and settings key
   so older portable builds cannot race this process for the same device. */
#include "xbus.h"
#include "battery_icon.h"
#include "status_events.h"
#include "updates.h"
#include <shellapi.h>
#include <dwmapi.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>

#define PRODUCT L"Steam Controller Desktop"
#include "ui_language.h"
#define CLASS_NAME L"PuckMouse.Window.01"
#define START_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define PREF_KEY L"Software\\PuckMouse"
#define TRAY (WM_APP+10)
#define SHOWME (WM_APP+11)
#define WINDOW_W 492
#define WINDOW_H 322
#define SETTINGS_H 558
#define BG RGB(15,21,30)
#define PANEL RGB(26,35,48)
#define INK RGB(241,246,253)
#define SOFT RGB(169,188,209)
#define ACCENT RGB(104,232,206)
#define LINE RGB(42,57,74)
#define ERROR_COLOR RGB(255,169,129)

enum {ID_PAUSE=101,ID_SLOW,ID_FAST,ID_LESS,ID_MORE,ID_AUTO,ID_INVERT,
      ID_COPY,ID_HIDE,ID_EXIT,ID_SHOW,ID_RETRY,ID_PASSIVE,ID_RESET,ID_MOUSE,ID_XBOX,
      ID_TICKS,ID_GLIDE,ID_SCROLL_GLIDE,ID_SCROLL_TICKS,
      ID_CLICK_SOFT,ID_CLICK_CLEAR,ID_CLICK_STRONG,ID_CLICK_SINGLE,ID_DIRECT,
      ID_SETTINGS,ID_BACK,ID_PADS,ID_NOTIFY,ID_CHARGE,
      ID_UPDATES,ID_CHECK,ID_DAILY,ID_RELEASE};
typedef struct {int id,x,y,w,h;TextId label;} Control;
static const Control controls[]={
    {ID_PAUSE,364,24,106,36,UI_PAUSE},
    {ID_MOUSE,22,208,218,42,UI_MOUSE},
    {ID_XBOX,252,208,218,42,UI_XBOX},
    {ID_SETTINGS,22,268,146,34,UI_SETTINGS},
    {ID_HIDE,321,268,149,34,UI_HIDE},
    {ID_BACK,16,16,100,36,UI_BACK},
    {ID_PADS,340,16,136,36,UI_PADS},
    {ID_SLOW,311,290,36,32,UI_MINUS},{ID_FAST,420,290,36,32,UI_PLUS},
    {ID_LESS,311,330,36,32,UI_MINUS},{ID_MORE,420,330,36,32,UI_PLUS},
    {ID_INVERT,28,377,436,30,UI_REVERSE},
    {ID_NOTIFY,28,410,436,30,UI_NOTIFY},
    {ID_AUTO,28,443,436,30,UI_STARTUP},
    {ID_COPY,16,503,211,37,UI_COPY},
    {ID_UPDATES,236,503,142,37,UI_UPDATES},
    {ID_EXIT,387,503,89,37,UI_EXIT}
};
static HWND win;
static HINSTANCE instance;
static HICON icon,smallIcon,batteryIcon;
static HFONT title,sub,body,medium,small,levelFont;
static NOTIFYICONDATAW tray;
static bool inTray,autostart,settings,notifyEnabled;
static LinkMonitor monitor;
static StatusEvents statusEvents;
static bool dailyCheck,manualCheck,pendingRelease,pendingLow,pendingOwner;
static HANDLE versionThread;
static ULONGLONG nextCheck;
static DWORD lastChecked;
static wchar_t available[48];
static unsigned linkUps,linkDowns;
static bool noticeFailed,checkLink;
static UINT trayCreated;
static int dpi=96;
static Prefs prefs;
static Info view;
static ULONGLONG copied;
static wchar_t command[32768];
static const TextId stateText[]={
    UI_LOOKING,UI_WAITING,UI_ACTIVE,UI_PAUSE,
    UI_STEAM,UI_LOCKED,UI_NO_ACCESS,
    UI_MODE_ERROR,UI_INPUT_ERROR,UI_PROBE_ERROR
};
_Static_assert(ARRAYSIZE(stateText)==PROBE_ERR+1,"Missing controller status");
static int px(int v) { return MulDiv(v,dpi,96); }
static int clamp(int x) { return x<20?20:x>300?300:x; }
static DWORD pref(const wchar_t *name,DWORD fallback) {
    DWORD v=0,bytes=sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER,PREF_KEY,name,RRF_RT_REG_DWORD,NULL,&v,&bytes)==ERROR_SUCCESS?v:fallback;
}
static void save_pref(const wchar_t *name,int val) {
    DWORD v=(DWORD)val;
    LSTATUS result=RegSetKeyValueW(HKEY_CURRENT_USER,PREF_KEY,name,REG_DWORD,&v,sizeof v);
    if(result!=ERROR_SUCCESS)
        MessageBoxW(win,tr(UI_SAVE_FAILED),PRODUCT,MB_ICONWARNING);
}
static void load_prefs(void) {
    notifyEnabled=pref(L"LinkNotifications",1)!=0;
    dailyCheck=pref(L"DailyUpdateCheck",1)!=0;
    lastChecked=pref(L"ReleaseCheckMinute",0);
    nextCheck=GetTickCount64()+15000;
    prefs.cfg.speed=clamp((int)pref(L"Speed",100));
    prefs.cfg.scroll=clamp((int)pref(L"Scroll",100));
    prefs.cfg.reverse=pref(L"Reverse",0)!=0;
    prefs.noTicks=pref(L"PadTicksOff",0)!=0;
    DWORD pulse=pref(L"RightPressLevel",CLICK_CLEAR);
    prefs.pressPulse=pulse>=CLICK_SOFT && pulse<=CLICK_SINGLE?(ClickPulse)pulse:CLICK_CLEAR;
    prefs.noScrollTicks=pref(L"ScrollTicksOff",0)!=0;
    prefs.cfg.noGlide=pref(L"PadGlideOff",0)!=0;
    prefs.cfg.directRight=pref(L"DirectRight",0)!=0;
    prefs.cfg.noScrollGlide=pref(L"ScrollGlideOff",0)!=0;
    wchar_t file[32768],value[32768];
    DWORD n=GetModuleFileNameW(NULL,file,ARRAYSIZE(file));
    if(n && n+12<ARRAYSIZE(command))
        swprintf(command,ARRAYSIZE(command),L"\"%ls\" --tray",file);
    DWORD bytes=sizeof value;
    autostart=command[0] && RegGetValueW(HKEY_CURRENT_USER,START_KEY,PRODUCT,
        RRF_RT_REG_SZ,NULL,value,&bytes)==ERROR_SUCCESS && !_wcsicmp(value,command);
}
static void toggle_auto(void) {
    LSTATUS status=ERROR_BAD_LENGTH;
    if(autostart) {
        status=RegDeleteKeyValueW(HKEY_CURRENT_USER,START_KEY,PRODUCT);
        if(status==ERROR_FILE_NOT_FOUND) status=ERROR_SUCCESS;
    } else if(command[0] && wcslen(command)<=260) {
        status=RegSetKeyValueW(HKEY_CURRENT_USER,START_KEY,PRODUCT,REG_SZ,
            command,(DWORD)((wcslen(command)+1)*sizeof(*command)));
    }
    if(status==ERROR_SUCCESS) autostart=!autostart;
    else MessageBoxW(win,tr(UI_AUTOSTART_FAILED),PRODUCT,MB_ICONWARNING);
}
static const wchar_t *transport(int pid) {
    switch(pid) {
        case PUCK:return L"Puck";
        case NEREID:return L"Nereid";
        case BLE:return L"Bluetooth";
        case WIRED:return L"USB-C";
        default:return L"—";
    }
}
static const wchar_t *headline(Info i) {
    if(i.state==ACTIVE && i.busError) return i.busStep==BUS_FIND?
        tr(UI_MISSING_BUS):tr(UI_XBOX_ERROR);
    if(i.state==ACTIVE && i.xbox) {
        if(!i.xReady) return tr(UI_CONNECTING_XBOX);
        if(i.tempMouse) return tr(UI_TEMP_MOUSE);
        return i.player?tr(UI_XINPUT_READY):tr(UI_SENDING);
    }
    if(i.state==WAITING && i.puckChannels) return tr(UI_PUCK_FOUND);
    if(i.state==ACTIVE && prefs.readOnly) return tr(UI_FALLBACK);
    if(i.state==LOOKING && i.vendorCount) return tr(UI_NO_CHANNEL);
    return tr(stateText[i.state]);
}
static void detail(wchar_t *buf,size_t len,Info i) {
    const wchar_t *hint=tr(UI_CONNECT_HINT);
    switch(i.state) {
        case ACTIVE:
            if(i.busError) {
                if(i.busStep==BUS_FIND) hint=tr(UI_BUS_HINT);
                else {
                    swprintf(buf,len,tr(UI_BUS_ERROR_HINT),i.busStep,i.busError);
                    return;
                }
            } else if(i.xbox) {
                if(!i.xReady) hint=tr(UI_XBOX_SETUP);
                else if(i.tempMouse) hint=tr(UI_RELEASE_R5);
                else if(i.neutral) hint=tr(UI_RELEASE_BUTTONS);
                else if(i.player) {
                    swprintf(buf,len,tr(UI_PLAYER_HINT),transport(i.pid),i.player);
                    return;
                } else hint=tr(UI_CHECK_GAMEPAD);
            } else if(prefs.readOnly) hint=tr(UI_DUPLICATE_INPUT);
            else if((i.pid==PUCK || i.pid==NEREID) && i.mi>=2) {
                swprintf(buf,len,tr(UI_CHANNEL_HINT),transport(i.pid),i.mi-1);
                return;
            } else {
                swprintf(buf,len,tr(UI_SWIPE_HINT),transport(i.pid));
                return;
            }
            break;
        case WAITING:hint=tr(UI_WAIT_HINT);break;
        case LOCKED:hint=tr(UI_LOCK_HINT);break;
        case STEAM:hint=tr(UI_STEAM_HINT);break;
        case PAUSE:hint=tr(UI_PAUSE_HINT);break;
        case NOACCESS:hint=tr(UI_ACCESS_HINT);break;
        case FEATURE_ERR:hint=tr(UI_FALLBACK_HINT);break;
        case INPUT_ERR:hint=tr(UI_INPUT_HINT);break;
        case PROBE_ERR:hint=tr(UI_RETRY_HINT);break;
        case LOOKING:if(i.vendorCount) hint=tr(UI_RECONNECT_HINT);break;
    }
    swprintf(buf,len,L"%ls",hint);
}
static const wchar_t *charge_state(Info i) {
    switch(i.battery.state) {
        case CHARGING:return tr(UI_CHARGING);
        case CHARGED:return tr(UI_CHARGED);
        case ON_BATTERY:return i.battery.percent<=20?tr(UI_LOW):tr(UI_ON_BATTERY);
        default:
            if(i.state==PAUSE || i.state==LOCKED) return tr(UI_UPDATES_PAUSED);
            return i.pid?tr(UI_WAITING_FOR_DATA):tr(UI_NO_DATA);
    }
}
static void charge_text(wchar_t *buf,size_t count,Info i) {
    if(i.battery.state)
        swprintf(buf,count,tr(UI_CHARGE_VALUE),(unsigned)i.battery.percent,charge_state(i));
    else swprintf(buf,count,tr(UI_CHARGE_UNKNOWN),charge_state(i));
}
static void copy_report(void) {
    Info i=snapshot();
    wchar_t data[1536];
    int n=swprintf(data,ARRAYSIZE(data),
        PRODUCT L" " VERSION L" x64\r\n%ls\r\n"
        L"Mode=%ls, speed=%d, scroll=%d, reverse=%d, glide=%d, scroll glide=%d, direct right=%d\r\n"
        L"Xbox=%d, temporary mouse=%d, live=%d, player=%d, stage=%lu, error=%lu\r\n"
        L"Valve collections=%d, open=%d, receiver slots=%d\r\n"
        L"Link=%ls, PID=%04X, MI=%d, state ID=%02X, input bytes=%d, feature bytes=%d\r\n"
        L"Packets=%llu, states=%llu, last ID=%02X\r\n"
        L"Battery state=%u, percent=%d, notify=%d, up=%u, down=%u, notice error=%d\r\n"
        L"Right ticks=%lu, enabled=%d, press level=%d, left ticks=%lu, enabled=%d, output error=%lu\r\n"
        L"Errors (Win32): open=%lu, read=%lu, feature=%lu, input=%lu\r\n",
        headline(i),prefs.readOnly?L"no-feature":L"normal",prefs.cfg.speed,prefs.cfg.scroll,
        (int)prefs.cfg.reverse,(int)(!prefs.cfg.noGlide && !prefs.cfg.directRight),
        (int)!prefs.cfg.noScrollGlide,(int)prefs.cfg.directRight,
        (int)i.xbox,(int)i.tempMouse,(int)i.xReady,i.player,i.busStep,i.busError,
        i.vendorCount,i.channels,i.puckChannels,transport(i.pid),
        (unsigned)i.pid,i.mi,(unsigned)i.id,i.bytes,i.featureBytes,
        (unsigned long long)i.packets,(unsigned long long)i.frames,(unsigned)i.lastId,
        (unsigned)i.battery.state,i.battery.state?(int)i.battery.percent:-1,
        (int)notifyEnabled,linkUps,linkDowns,(int)noticeFailed,
        i.ticks,(int)!prefs.noTicks,(int)(prefs.cfg.directRight?CLICK_STRONG:prefs.pressPulse),
        i.scrollTicks,(int)!prefs.noScrollTicks,i.tickError,
        i.openError,i.readError,i.featureError,i.inputError);
    if(n<0) return;
    SIZE_T size=(n+1)*sizeof(*data);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,size);
    void *copy=mem?GlobalLock(mem):NULL;
    if(copy) {
        memcpy(copy,data,size);
        GlobalUnlock(mem);
        if(OpenClipboard(win)) {
            if(EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,mem)) {
                mem=NULL; copied=GetTickCount64()+2200;
            }
            CloseClipboard();
        }
    }
    if(mem) GlobalFree(mem);
    if(!copied) MessageBoxW(win,data,tr(UI_REPORT_TITLE),MB_OK);
}
static HFONT make_font(int height,int weight) {
    return CreateFontW(-px(height),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
}
static void block(HDC dc,int x,int y,int w,int h,int radius,COLORREF color) {
    HBRUSH b=CreateSolidBrush(color);
    HGDIOBJ old=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
    RoundRect(dc,px(x),px(y),px(x+w),px(y+h),px(radius*2),px(radius*2));
    SelectObject(dc,old);SelectObject(dc,pen);DeleteObject(b);
}
static void label(HDC dc,const wchar_t *txt,HFONT font,COLORREF c,int x,int y,int w,int h,UINT align) {
    RECT area={px(x),px(y),px(x+w),px(y+h)};
    HGDIOBJ previous=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,c);
    DrawTextW(dc,txt,-1,&area,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|align);
    SelectObject(dc,previous);
}
#include "keyboard_view.h"
#include "quick_view.h"
static void paint_xbox(HDC dc,PadReport pad) {
    const wchar_t *names[]={L"A",L"B",L"X",L"Y",L"LB",L"RB",L"L3",L"R3",
        L"↑",L"↓",L"←",L"→",L"Back",L"Start",L"Guide"};
    const unsigned masks[]={0x1000,0x2000,0x4000,0x8000,0x100,0x200,0x40,0x80,
        1,2,4,8,0x20,0x10,0x400};
    for(int k=0;k<15;k++) {
        int w=k<8?51:59;
        int x=42+(k%8)*(k<8?56:64);
        int y=k<8?179:214;
        bool on=(pad.buttons&masks[k])!=0;
        block(dc,x,y,w,29,6,on?ACCENT:LINE);
        label(dc,names[k],medium,on?BG:INK,x,y,w,29,DT_CENTER);
    }
    for(int k=0;k<2;k++) {
        int x=k?273:43;
        int trigger=k?pad.rt:pad.lt;
        label(dc,k?L"RT":L"LT",medium,INK,x,249,34,26,DT_LEFT);
        block(dc,x+30,259,134,7,3,LINE);
        if(trigger) block(dc,x+30,259,1+133*trigger/255,7,3,ACCENT);
        wchar_t value[40];
        swprintf(value,ARRAYSIZE(value),L"%u%%",(unsigned)(trigger*100+127)/255);
        label(dc,value,small,SOFT,x+165,249,49,26,DT_RIGHT);
        swprintf(value,ARRAYSIZE(value),L"%ls   X %d   Y %d",k?L"R":L"L",k?pad.rx:pad.lx,k?pad.ry:pad.ly);
        label(dc,value,small,SOFT,x,274,218,24,DT_LEFT);
    }
    block(dc,43,302,447,1,0,LINE);
    label(dc,tr(UI_HOLD_R5),medium,ACCENT,43,306,447,30,DT_LEFT);
}
static COLORREF status_color(Info i) {
    if(i.state==ACTIVE && (i.busError || prefs.readOnly)) return ERROR_COLOR;
    if(i.state==ACTIVE) return ACCENT;
    if(i.state>=NOACCESS) return ERROR_COLOR;
    return i.state==STEAM?RGB(114,180,255):RGB(239,197,117);
}
static void paint_charge(HDC dc) {
    Info i=view;
    int pct=i.battery.percent;
    bool valid=i.battery.state!=0;
    COLORREF tint=!valid?SOFT:battery_band(i.battery)?ERROR_COLOR:ACCENT;
    wchar_t text[12]=L"—";
    if(valid) swprintf(text,ARRAYSIZE(text),L"%d%%",pct);
    block(dc,0,0,448,108,16,PANEL);
    label(dc,tr(UI_BATTERY),medium,INK,20,13,200,24,DT_LEFT);
    label(dc,charge_state(i),body,tint,213,13,215,24,DT_RIGHT);
    label(dc,text,levelFont,valid?INK:SOFT,18,36,129,58,DT_LEFT);
    /* Each bar represents 5%. The last one is only partially filled. */
    for(int k=0;k<20;k++) {
        int x=148+14*k;
        block(dc,x,53,10,26,3,RGB(53,69,87));
        int part=valid?pct-5*k:0;
        if(part>0) block(dc,x,53,part>=5?10:2*part,26,part>=3?3:1,tint);
    }
}
static void paint(HDC dc) {
    Info i=view;
    RECT rect;
    GetClientRect(win,&rect);
    HBRUSH bg=CreateSolidBrush(BG); FillRect(dc,&rect,bg); DeleteObject(bg);
    wchar_t text[160];
    detail(text,ARRAYSIZE(text),i);
    if(!settings) {
        DrawIconEx(dc,px(20),px(19),icon,px(46),px(46),0,NULL,DI_NORMAL);
        label(dc,L"Steam Controller",title,INK,78,12,283,34,DT_LEFT);
        if(i.state==ACTIVE && !i.xbox && !i.busError && !prefs.readOnly)
            swprintf(text,ARRAYSIZE(text),tr(UI_CONNECTED),transport(i.pid));
        else if(i.state==WAITING && i.puckChannels) wcscpy(text,tr(UI_PUCK_HINT));
        else if(i.state==LOOKING && !i.vendorCount) wcscpy(text,tr(UI_NO_DEVICE));
        else swprintf(text,ARRAYSIZE(text),L"%ls",headline(i));
        COLORREF color=status_color(i);
        block(dc,79,53,8,8,4,color);
        label(dc,text,small,color,94,44,266,25,DT_LEFT);
        if(!i.xbox && !prefs.readOnly && i.state==ACTIVE)
            label(dc,tr(UI_KEYBOARD_HINT),small,SOFT,165,268,162,34,DT_CENTER);
        return;
    }
    label(dc,tr(UI_SETTINGS),sub,INK,125,16,207,36,DT_CENTER);
    if(i.state==ACTIVE && !i.xbox && !i.busError && !prefs.readOnly)
        wcscpy(text,tr(UI_MODE_HINT));
    label(dc,text,small,SOFT,18,57,456,24,DT_CENTER);
    block(dc,16,88,460,175,13,PANEL);
    if(i.xbox && !i.tempMouse) {
        POINT before;
        SetViewportOrgEx(dc,-px(20),-px(79),&before);
        paint_xbox(dc,i.pad);
        SetViewportOrgEx(dc,before.x,before.y,NULL);
    } else {
        const wchar_t *keys[]={tr(UI_RIGHT_MOVE),tr(UI_LEFT_CLICK),
            tr(UI_RIGHT_CLICK),tr(UI_LEFT_PAD),tr(UI_PRESS_LEFT_PAD),L"LB / RB"};
        const wchar_t *values[]={prefs.cfg.directRight?tr(UI_DIRECT_POINTER):tr(UI_POINTER),tr(UI_LMB),tr(UI_RMB),
            tr(UI_SCROLL),tr(UI_MMB),tr(UI_NAVIGATE)};
        bool lit[]={i.padR||i.stick,i.held&LMB,i.held&RMB,i.padL,i.held&MMB,i.held&(BACK_BTN|NEXT_BTN)};
        for(int j=0;j<6;j++) {
            int y=97+j*26;
            if(lit[j]) block(dc,24,y+1,444,25,6,RGB(27,65,66));
            label(dc,keys[j],medium,lit[j]?ACCENT:INK,34,y,259,26,DT_LEFT);
            label(dc,values[j],body,lit[j]?ACCENT:SOFT,293,y,165,26,DT_RIGHT);
        }
    }
    block(dc,16,276,460,209,13,PANEL);
    for(int j=0;j<2;j++) {
        int value=j?prefs.cfg.scroll:prefs.cfg.speed, y=290+40*j;
        label(dc,j?tr(UI_SCROLL_SPEED):tr(UI_POINTER_SPEED),medium,INK,36,y,169,32,DT_LEFT);
        block(dc,205,y+14,88,5,3,LINE);
        block(dc,205,y+14,88*value/300,5,3,ACCENT);
        swprintf(text,ARRAYSIZE(text),L"%d%%",value);
        label(dc,text,medium,INK,347,y,73,32,DT_CENTER);
    }
    block(dc,36,369,420,1,0,LINE);
}
static void draw_control(const DRAWITEMSTRUCT *d) {
    int id=(int)d->CtlID;
    if(id==ID_CHARGE) {
        HBRUSH bg=CreateSolidBrush(BG);
        FillRect(d->hDC,&d->rcItem,bg); DeleteObject(bg);
        paint_charge(d->hDC);
        return;
    }
    const Control *c=NULL;
    for(unsigned j=0;j<ARRAYSIZE(controls);j++) if(controls[j].id==id) c=&controls[j];
    if(!c) return;
    HDC dc=d->hDC;
    bool inside=(id>=ID_SLOW && id<=ID_INVERT) || id==ID_NOTIFY;
    bool down=(d->itemState&ODS_SELECTED)!=0;
    HBRUSH bg=CreateSolidBrush(inside?PANEL:BG);
    FillRect(dc,&d->rcItem,bg); DeleteObject(bg);
    if(id==ID_AUTO || id==ID_INVERT || id==ID_NOTIFY) {
        bool on=id==ID_AUTO?autostart:id==ID_NOTIFY?notifyEnabled:prefs.cfg.reverse;
        label(dc,tr(c->label),body,down?ACCENT:INK,8,0,c->w-62,c->h,DT_LEFT);
        block(dc,c->w-42,5,40,21,11,on?ACCENT:RGB(71,88,107));
        block(dc,c->w-(on?21:39),8,15,15,8,on?BG:INK);
    } else {
        const wchar_t *txt=tr(c->label);
        if(id==ID_BACK) txt=tr(UI_BACK_BUTTON);
        if(id==ID_PADS) txt=tr(UI_PADS_BUTTON);
        if(id==ID_SETTINGS) txt=tr(UI_SETTINGS_BUTTON);
        if(id==ID_PAUSE && prefs.paused) txt=tr(UI_RESUME);
        if(id==ID_COPY && copied) txt=tr(UI_COPIED);
        if(id==ID_UPDATES && available[0]) txt=tr(UI_NEW_RELEASE);
        bool primary=(id==ID_XBOX && view.xbox) || (id==ID_MOUSE && !view.xbox) ||
            (id==ID_PAUSE && prefs.paused) || (id==ID_UPDATES && available[0]);
        COLORREF fill=primary?(down?RGB(68,194,179):ACCENT):
            (down?RGB(65,84,108):inside?RGB(44,59,78):PANEL);
        bool flat=id==ID_SETTINGS || id==ID_HIDE;
        if(!flat || down) block(dc,0,0,c->w,c->h,10,fill);
        label(dc,txt,inside?sub:medium,primary?BG:flat?SOFT:INK,flat?4:0,0,c->w-(flat?8:0),c->h,
              id==ID_SETTINGS?DT_LEFT:id==ID_HIDE?DT_RIGHT:DT_CENTER);
    }
    if(d->itemState&ODS_FOCUS && !(d->itemState&ODS_NOFOCUSRECT)) {
        RECT box=d->rcItem; InflateRect(&box,-px(3),-px(3)); DrawFocusRect(dc,&box);
    }
}
static bool advanced(int id) {
    return id==ID_BACK || id==ID_PADS || id==ID_AUTO || id==ID_NOTIFY || id==ID_UPDATES ||
           id==ID_INVERT || id==ID_COPY || id==ID_EXIT || (id>=ID_SLOW && id<=ID_MORE);
}
static void page(bool more) {
    if(settings==more) return;
    settings=more;
    RECT box,client; GetWindowRect(win,&box);GetClientRect(win,&client);
    int height=box.bottom-box.top-client.bottom+px(more?SETTINGS_H:WINDOW_H);
    MONITORINFO mi={.cbSize=sizeof(mi)};
    int y=box.top;
    if(GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi)) {
        if(y+height>mi.rcWork.bottom) y=mi.rcWork.bottom-height;
        if(y<mi.rcWork.top) y=mi.rcWork.top;
    }
    SetWindowPos(win,NULL,box.left,y,box.right-box.left,height,SWP_NOZORDER|SWP_NOACTIVATE);
    for(unsigned j=0;j<ARRAYSIZE(controls);j++)
        ShowWindow(GetDlgItem(win,controls[j].id),advanced(controls[j].id)==more?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(win,ID_CHARGE),more?SW_HIDE:SW_SHOWNA);
    if(IsWindowVisible(win)) SetFocus(GetDlgItem(win,more?ID_BACK:ID_SETTINGS));
    RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void show(void) {
    ShowWindow(win,SW_RESTORE);
    SetForegroundWindow(win);
    RedrawWindow(win,NULL,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void set_tray(void) {
    static Battery shown;
    static int iconSize;
    int size=GetSystemMetrics(SM_CXSMICON);
    HICON old=batteryIcon;
    if(iconSize!=size || view.battery.state!=shown.state || view.battery.percent!=shown.percent) {
        shown=view.battery;
        iconSize=size;
        batteryIcon=make_battery_icon(shown,size);
    }
    tray.hIcon=batteryIcon?batteryIcon:smallIcon;
    wchar_t battery[80];
    charge_text(battery,ARRAYSIZE(battery),view);
    swprintf(tray.szTip,ARRAYSIZE(tray.szTip),PRODUCT L"\n%ls\n%ls",headline(view),battery);
    if(!inTray || !Shell_NotifyIconW(NIM_MODIFY,&tray))
        inTray=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
    if(old && old!=batteryIcon) DestroyIcon(old);
}
static HWND notice;
static COLORREF noticeColor;
static wchar_t noticeTitle[80],noticeDetail[96];
static LRESULT CALLBACK notice_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST:return HTTRANSPARENT;
        case WM_TIMER: KillTimer(h,1); ShowWindow(h,SW_HIDE); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
            RECT r;GetClientRect(h,&r);
            HBRUSH bg=CreateSolidBrush(PANEL);FillRect(dc,&r,bg);DeleteObject(bg);
            DrawIconEx(dc,px(16),px(19),icon,px(40),px(40),0,NULL,DI_NORMAL);
            label(dc,noticeTitle,sub,noticeColor,70,10,306,31,DT_LEFT);
            label(dc,noticeDetail,small,SOFT,70,41,306,24,DT_LEFT);
            EndPaint(h,&ps);
            return 0;
        }
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static bool show_notice(const wchar_t *heading,const wchar_t *detailText,COLORREF color) {
    if(!notice) {
        WNDCLASSW wc={.hInstance=instance,.lpfnWndProc=notice_proc,.lpszClassName=L"SCD.LinkNotice"};
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
        notice=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            wc.lpszClassName,tr(UI_NOTICE_TITLE),WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
        if(!notice || !SetLayeredWindowAttributes(notice,0,250,LWA_ALPHA)) return false;
    }
    noticeColor=color;
    swprintf(noticeTitle,ARRAYSIZE(noticeTitle),L"%ls",heading);
    swprintf(noticeDetail,ARRAYSIZE(noticeDetail),L"%ls",detailText);
    RECT work;
    if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)) return false;
    int w=px(390),h=px(78);
    SetWindowRgn(notice,CreateRoundRectRgn(0,0,w+1,h+1,px(24),px(24)),FALSE);
    if(!SetWindowPos(notice,HWND_TOPMOST,work.right-w-px(18),work.bottom-h-px(18),
                     w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW)) return false;
    RedrawWindow(notice,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    if(!SetTimer(notice,1,3600,NULL)) { ShowWindow(notice,SW_HIDE);return false; }
    return IsWindowVisible(notice)!=FALSE;
}
static void link_notice(LinkEvent e) {
    if(!notifyEnabled || e==LINK_QUIET) return;
    bool up=e==LINK_UP;
    wchar_t text[64]=L"Steam Controller";
    if(up) swprintf(text,ARRAYSIZE(text),L"Steam Controller · %ls",transport(view.pid));
    noticeFailed=!show_notice(tr(up?UI_LINK_UP:UI_LINK_DOWN),text,up?ACCENT:ERROR_COLOR);
    if(!noticeFailed) {
        if(up) ++linkUps;
        else ++linkDowns;
    }
    if(checkLink) {
        char line[96]; DWORD written;
        int size=snprintf(line,sizeof line,"%llu link=%s visible=%d\r\n",
            (unsigned long long)GetTickCount64(),up?"up":"down",!noticeFailed);
        if(size>0 && (size_t)size<sizeof line)
            WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,(DWORD)size,&written,NULL);
    }
}
static void hide(void) {
    if(!inTray) set_tray();
    if(inTray) { ShowWindow(win,SW_HIDE);page(false); }
    else ShowWindow(win,SW_MINIMIZE);
}
#include "update_view.h"
static void status_notices(bool failedSleep) {
    ControlOwner owner=view.pid && view.state==STEAM?CONTROL_STEAM:
        view.pid && view.state==ACTIVE?CONTROL_APP:CONTROL_UNKNOWN;
    if(owner_changed(&statusEvents,owner)) pendingOwner=notifyEnabled;
    if(low_alert(&statusEvents,view.battery)) pendingLow=notifyEnabled;
    if(view.battery.state && !battery_band(view.battery)) pendingLow=false;
    if(!notifyEnabled) pendingLow=pendingOwner=false;
    if(failedSleep) {
        show_notice(tr(UI_SLEEP_FAILED),PRODUCT,ERROR_COLOR);
        return;
    }
    if(view.state==LOCKED || (notice && IsWindowVisible(notice))) return;
    wchar_t text[96];
    if(pendingLow && view.pid && battery_band(view.battery)) {
        pendingLow=false;
        swprintf(text,ARRAYSIZE(text),tr(UI_BATTERY_ALERT),(unsigned)view.battery.percent);
        show_notice(text,tr(UI_PLUG_IN),ERROR_COLOR);
    } else if(pendingOwner && owner!=CONTROL_UNKNOWN) {
        pendingOwner=false;
        if(owner==CONTROL_STEAM) show_notice(tr(UI_STEAM_TAKES),tr(UI_STEAM_DETAIL),ACCENT);
        else show_notice(tr(view.xbox?UI_XBOX:UI_APP_TAKES),PRODUCT,ACCENT);
    } else if(pendingRelease && available[0]) {
        pendingRelease=false;
        swprintf(text,ARRAYSIZE(text),tr(UI_UPDATE_INFO),available);
        show_notice(tr(UI_NEW_RELEASE),text,ACCENT);
    }
}
static void refresh(void) {
    Info i=snapshot();
    bool wasOpen=view.keys.open;
    bool wasQuick=view.quick.open;
    bool failedSleep=view.sleepFailures!=i.sleepFailures;
    bool quickChanged=wasQuick!=i.quick.open || view.quick.index!=i.quick.index ||
        view.quick.confirm!=i.quick.confirm || view.quick.hold!=i.quick.hold;
    bool keyboardChanged=memcmp(&view.keys,&i.keys,sizeof i.keys)!=0;
    bool modeChanged=view.xbox!=i.xbox;
    bool chargeChanged=view.battery.state!=i.battery.state || view.battery.percent!=i.battery.percent;
    bool trayChanged=chargeChanged || modeChanged || view.busError!=i.busError || view.xReady!=i.xReady ||
        view.tempMouse!=i.tempMouse || i.player!=view.player || i.state!=view.state || i.pid!=view.pid || i.puckChannels!=view.puckChannels;
    bool changed=trayChanged || i.vendorCount!=view.vendorCount || (settings && (view.neutral!=i.neutral || memcmp(&i.pad,&view.pad,sizeof i.pad) ||
         i.padR!=view.padR || i.padL!=view.padL || i.stick!=view.stick ||
        view.held!=i.held || i.mi!=view.mi));
    view=i;
    if(quickChanged || view.quick.open) update_quick(wasQuick,quickChanged);
    if(keyboardChanged) update_keyboard(wasOpen);
    if(wasQuick!=view.quick.open || wasOpen!=view.keys.open)
        SetTimer(win,1,view.quick.open || view.keys.open?16:80,NULL);
    if(modeChanged) {
        InvalidateRect(GetDlgItem(win,ID_MOUSE),NULL,FALSE);
        InvalidateRect(GetDlgItem(win,ID_XBOX),NULL,FALSE);
    }
    if(trayChanged || !inTray) set_tray();
    if(trayChanged) {
        wchar_t text[80]; charge_text(text,ARRAYSIZE(text),view);
        SetWindowTextW(GetDlgItem(win,ID_CHARGE),text);
        InvalidateRect(GetDlgItem(win,ID_CHARGE),NULL,FALSE);
    }
    bool watch=!prefs.paused && !(i.state==STEAM && !i.channels && i.openError) &&
               i.state!=PAUSE && i.state!=LOCKED &&
               i.state!=NOACCESS && i.state!=PROBE_ERR;
    link_notice(observe_link(&monitor,watch,i.pid!=0,GetTickCount64()));
    status_notices(failedSleep);
    if(changed && IsWindowVisible(win)) InvalidateRect(win,NULL,FALSE);
    if(copied && GetTickCount64()>=copied) {
        copied=0; InvalidateRect(GetDlgItem(win,ID_COPY),NULL,FALSE);
    }
    poll_version();
}
static void popup(int source);
static void action(int id) {
    bool reopen=false;
    switch(id) {
        case ID_MOUSE: select_mode(false);return;
        case ID_XBOX:
            if(prefs.readOnly) {
                MessageBoxW(win,tr(UI_DISABLE_FALLBACK),
                    L"Xbox 360",MB_ICONINFORMATION);return;
            }
            if(!bus_present()) {
                if(MessageBoxW(win,tr(UI_DRIVER_PROMPT),
                    tr(UI_DRIVER_TITLE),MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)==IDYES) {
                    if((INT_PTR)ShellExecuteW(win,L"open",
                        L"https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0",NULL,NULL,SW_SHOWNORMAL)<=32)
                        MessageBoxW(win,tr(UI_BROWSER_ERROR),PRODUCT,MB_ICONWARNING);
                }
                return;
            }
            select_mode(true);return;
        case ID_SETTINGS: show();page(true);return;
        case ID_BACK: page(false);return;
        case ID_PADS: case ID_UPDATES: popup(id);return;
        case ID_RELEASE: open_release();return;
        case ID_CHECK: begin_check(true);return;
        case ID_DAILY:
            dailyCheck=!dailyCheck;
            save_pref(L"DailyUpdateCheck",dailyCheck);
            if(!dailyCheck) pendingRelease=false;
            else nextCheck=GetTickCount64()+1000;
            return;
        case ID_NOTIFY:
            notifyEnabled=!notifyEnabled;
            if(!notifyEnabled && notice) ShowWindow(notice,SW_HIDE);
            save_pref(L"LinkNotifications",notifyEnabled);
            break;
        case ID_SHOW: page(false);show();return;
        case ID_HIDE: hide();return;
        case ID_EXIT: DestroyWindow(win);return;
        case ID_AUTO: toggle_auto();break;
        case ID_TICKS:
            prefs.noTicks=!prefs.noTicks;
            save_pref(L"PadTicksOff",prefs.noTicks);
            break;
        case ID_DIRECT:
            prefs.cfg.directRight=!prefs.cfg.directRight;
            save_pref(L"DirectRight",prefs.cfg.directRight);
            break;
        case ID_CLICK_SOFT:case ID_CLICK_CLEAR:case ID_CLICK_STRONG:case ID_CLICK_SINGLE:
            if(prefs.cfg.directRight) return;
            prefs.pressPulse=(ClickPulse)(CLICK_SOFT+id-ID_CLICK_SOFT);
            save_pref(L"RightPressLevel",prefs.pressPulse);
            break;
        case ID_SCROLL_TICKS:
            prefs.noScrollTicks=!prefs.noScrollTicks;
            save_pref(L"ScrollTicksOff",prefs.noScrollTicks);
            break;
        case ID_GLIDE:
            if(prefs.cfg.directRight) return;
            prefs.cfg.noGlide=!prefs.cfg.noGlide;
            save_pref(L"PadGlideOff",prefs.cfg.noGlide);
            break;
        case ID_SCROLL_GLIDE:
            prefs.cfg.noScrollGlide=!prefs.cfg.noScrollGlide;
            save_pref(L"ScrollGlideOff",prefs.cfg.noScrollGlide);
            break;
        case ID_PAUSE:
            prefs.paused=!prefs.paused; reopen=true;
            SetWindowTextW(GetDlgItem(win,ID_PAUSE),prefs.paused?tr(UI_RESUME):tr(UI_PAUSE));
            break;
        case ID_INVERT:
            prefs.cfg.reverse=!prefs.cfg.reverse;
            save_pref(L"Reverse",prefs.cfg.reverse);
            break;
        case ID_SLOW:case ID_FAST:
            prefs.cfg.speed=clamp(prefs.cfg.speed+(id==ID_FAST?10:-10));
            save_pref(L"Speed",prefs.cfg.speed); break;
        case ID_LESS:case ID_MORE:
            prefs.cfg.scroll=clamp(prefs.cfg.scroll+(id==ID_MORE?10:-10));
            save_pref(L"Scroll",prefs.cfg.scroll); break;
        case ID_COPY: copy_report();break;
        case ID_RETRY: reopen=true;break;
        case ID_RESET:
            prefs.cfg.speed=prefs.cfg.scroll=100;
            prefs.cfg.reverse=false;
            save_pref(L"Speed",100); save_pref(L"Scroll",100);save_pref(L"Reverse",0);
            break;
        case ID_PASSIVE:
            if(!prefs.readOnly && MessageBoxW(win,
                tr(UI_FALLBACK_PROMPT),
                tr(UI_FALLBACK),MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES) return;
            prefs.readOnly=!prefs.readOnly; reopen=true;
            break;
        default: return;
    }
    if(reopen) observe_link(&monitor,false,false,0);
    set_prefs(prefs,reopen);
    RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static HMENU pad_menu(void) {
    HMENU menu=CreatePopupMenu();
    if(!menu) return NULL;
    AppendMenuW(menu,MF_STRING|(prefs.cfg.directRight?MF_CHECKED:0),ID_DIRECT,tr(UI_DIRECT_RIGHT));
    AppendMenuW(menu,MF_STRING|(!prefs.noTicks?MF_CHECKED:0),ID_TICKS,tr(UI_RIGHT_TICKS));
    HMENU clicks=CreatePopupMenu();
    if(clicks) {
        AppendMenuW(clicks,MF_STRING,ID_CLICK_SOFT,tr(UI_SOFT));
        AppendMenuW(clicks,MF_STRING,ID_CLICK_CLEAR,tr(UI_CLEAR));
        AppendMenuW(clicks,MF_STRING,ID_CLICK_STRONG,tr(UI_STRONG));
        AppendMenuW(clicks,MF_STRING,ID_CLICK_SINGLE,tr(UI_SINGLE));
        CheckMenuRadioItem(clicks,ID_CLICK_SOFT,ID_CLICK_SINGLE,
                           ID_CLICK_SOFT+prefs.pressPulse-CLICK_SOFT,MF_BYCOMMAND);
        if(!AppendMenuW(menu,MF_POPUP|((prefs.noTicks || prefs.cfg.directRight)?MF_GRAYED:0),
                        (UINT_PTR)clicks,tr(UI_CLICK))) DestroyMenu(clicks);
    }
    AppendMenuW(menu,MF_STRING|(!prefs.noScrollTicks?MF_CHECKED:0),ID_SCROLL_TICKS,tr(UI_LEFT_TICKS));
    AppendMenuW(menu,MF_STRING|(prefs.cfg.directRight?MF_GRAYED:!prefs.cfg.noGlide?MF_CHECKED:0),ID_GLIDE,tr(UI_RIGHT_GLIDE));
    AppendMenuW(menu,MF_STRING|(!prefs.cfg.noScrollGlide?MF_CHECKED:0),ID_SCROLL_GLIDE,tr(UI_LEFT_GLIDE));
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,ID_RESET,tr(UI_RESET));
    return menu;
}
static void popup(int source) {
    HMENU menu=source==ID_PADS?pad_menu():source==ID_UPDATES?updates_menu():CreatePopupMenu();
    if(!menu) return;
    POINT point;
    if(source) {
        RECT r;GetWindowRect(GetDlgItem(win,source),&r);
        point=(POINT){r.left,r.bottom};
    } else {
        GetCursorPos(&point);
        wchar_t text[80];charge_text(text,ARRAYSIZE(text),view);
        AppendMenuW(menu,MF_STRING,ID_SHOW,tr(UI_OPEN));
        SetMenuDefaultItem(menu,ID_SHOW,FALSE);
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,text);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING|(!view.xbox?MF_CHECKED:0),ID_MOUSE,tr(UI_MOUSE));
        AppendMenuW(menu,MF_STRING|(view.xbox?MF_CHECKED:0),ID_XBOX,L"Xbox 360");
        AppendMenuW(menu,MF_STRING,ID_PAUSE,prefs.paused?tr(UI_RESUME):tr(UI_PAUSE));
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING,ID_SETTINGS,tr(UI_SETTINGS));
        HMENU options=pad_menu();
        if(options && !AppendMenuW(menu,MF_POPUP,(UINT_PTR)options,tr(UI_PADS))) DestroyMenu(options);
        HMENU updates=updates_menu();
        if(updates && !AppendMenuW(menu,MF_POPUP,(UINT_PTR)updates,tr(available[0]?UI_NEW_RELEASE:UI_UPDATES)))
            DestroyMenu(updates);
        HMENU tools=CreatePopupMenu();
        if(tools) {
            AppendMenuW(tools,MF_STRING,ID_RETRY,tr(UI_RETRY));
            AppendMenuW(tools,MF_STRING,ID_COPY,tr(UI_COPY));
            AppendMenuW(tools,MF_STRING|(prefs.readOnly?MF_CHECKED:0),ID_PASSIVE,tr(UI_FALLBACK));
            if(!AppendMenuW(menu,MF_POPUP,(UINT_PTR)tools,tr(UI_DIAGNOSTICS))) DestroyMenu(tools);
        }
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING,ID_EXIT,tr(UI_EXIT));
    }
    SetForegroundWindow(win);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,point.x,point.y,0,win,NULL);
    DestroyMenu(menu);
    PostMessageW(win,WM_NULL,0,0);
    if(id) action(id);
}
static LRESULT CALLBACK window_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if(trayCreated && msg==trayCreated) {inTray=false;set_tray();return 0;}
    switch(msg) {
        case WM_CREATE:
            win=h;
            for(unsigned j=0;j<ARRAYSIZE(controls);j++) {
                const Control *c=&controls[j];
                DWORD style=WS_CHILD|WS_TABSTOP|BS_OWNERDRAW|(advanced(c->id)?0:WS_VISIBLE);
                if(!CreateWindowExW(0,L"BUTTON",tr(c->label),style,
                    px(c->x),px(c->y),px(c->w),px(c->h),h,(HMENU)(INT_PTR)c->id,instance,NULL)) return -1;
            }
            if(!CreateWindowExW(0,L"STATIC",tr(UI_BATTERY),WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,
                px(22),px(82),px(448),px(108),h,(HMENU)(INT_PTR)ID_CHARGE,instance,NULL)) return -1;
            return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc=BeginPaint(h,&ps);
            RECT r;GetClientRect(h,&r);
            HDC buffer=CreateCompatibleDC(dc);
            HBITMAP image=CreateCompatibleBitmap(dc,r.right,r.bottom);
            HGDIOBJ old=SelectObject(buffer,image);
            paint(buffer);
            BitBlt(dc,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);
            SelectObject(buffer,old);DeleteObject(image);DeleteDC(buffer);
            EndPaint(h,&ps);
            return 0;
        }
        case WM_DRAWITEM:draw_control((DRAWITEMSTRUCT*)lp);return TRUE;
        case WM_TIMER:refresh();return 0;
        case WM_COMMAND:
            if(LOWORD(wp)==IDCANCEL) { if(settings) page(false); else hide(); }
            else if(HIWORD(wp)==BN_CLICKED) action(LOWORD(wp));
            return 0;
        case WM_SYSCOMMAND:
            if((wp&0xfff0)==SC_MINIMIZE && inTray) { hide();return 0; }
            break;
        case SHOWME: page(false);show();return 0;
        case TRAY:
            if(lp==WM_LBUTTONUP || lp==NIN_KEYSELECT || lp==NIN_BALLOONUSERCLICK) action(ID_SHOW);
            else if(lp==WM_RBUTTONUP) popup(0);
            return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_APMRESUMEAUTOMATIC || wp==PBT_APMRESUMESUSPEND) {
                observe_link(&monitor,false,false,0);
                set_prefs(prefs,true);
            }
            return TRUE;
        case WM_ENDSESSION: if(wp) DestroyWindow(h);return 0;
        case WM_CLOSE: hide();return 0;
        case WM_DESTROY:
            if(quickWindow) DestroyWindow(quickWindow);
            if(keyboardWindow) DestroyWindow(keyboardWindow);
            if(notice) DestroyWindow(notice);
            KillTimer(h,1);
            if(inTray) Shell_NotifyIconW(NIM_DELETE,&tray);
            if(batteryIcon) DestroyIcon(batteryIcon);
            if(versionThread) CloseHandle(versionThread);
            stop_reader();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE prev,LPWSTR args,int showCmd) {
    (void)prev;(void)args;(void)showCmd;
    int argc=0;
    wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    LaunchOptions options=launch_options(GetUserDefaultUILanguage(),argv?argc:0,argv);
    if(argv) LocalFree(argv);
    uiLanguage=options.language;
    checkLink=options.checkLink;
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\PuckMouse.Desktop.01");
    if(!mutex) return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND h=FindWindowW(CLASS_NAME,NULL);
        if(h) {
            wchar_t name[80]={0};
            GetWindowTextW(h,name,ARRAYSIZE(name));
            PostMessageW(h,SHOWME,0,0);
            if(!wcsstr(name,VERSION))
                MessageBoxW(NULL,tr(UI_PREVIOUS_VERSION),
                    PRODUCT,MB_ICONINFORMATION);
        }
        CloseHandle(mutex);return 0;
    }
    instance=app;load_prefs();
    HDC screen=GetDC(NULL);
    dpi=GetDeviceCaps(screen,LOGPIXELSY);
    ReleaseDC(NULL,screen);
    RECT work;
    if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0))
        work=(RECT){0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT rect;
    do {
        rect=(RECT){0,0,px(WINDOW_W),px(SETTINGS_H)};
        AdjustWindowRectEx(&rect,style,FALSE,0);
        if((rect.bottom-rect.top<=work.bottom-work.top && rect.right-rect.left<=work.right-work.left)
            || dpi<=72) break;
        dpi-=4;
    } while(1);
    rect=(RECT){0,0,px(WINDOW_W),px(WINDOW_H)};
    AdjustWindowRectEx(&rect,style,FALSE,0);
    title=make_font(23,650); sub=make_font(19,600);levelFont=make_font(42,650);
    body=make_font(15,400); medium=make_font(15,600); small=make_font(14,400);
    icon=(HICON)LoadImageW(app,MAKEINTRESOURCEW(101),IMAGE_ICON,px(48),px(48),LR_DEFAULTCOLOR);
    smallIcon=(HICON)LoadImageW(app,MAKEINTRESOURCEW(101),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
    WNDCLASSEXW wc={0};
    wc.cbSize=sizeof wc; wc.hInstance=app; wc.hIcon=icon; wc.hIconSm=smallIcon;
    wc.hCursor=LoadCursorW(NULL,IDC_ARROW); wc.lpfnWndProc=window_proc;wc.lpszClassName=CLASS_NAME;
    if(!RegisterClassExW(&wc)) return 1;
    int w=rect.right-rect.left,h=rect.bottom-rect.top;
    win=CreateWindowExW(WS_EX_CONTROLPARENT,CLASS_NAME,PRODUCT L"  " VERSION,style,
        work.left+(work.right-work.left-w)/2,work.top+(work.bottom-work.top-h)/2,
        w,h,NULL,NULL,app,NULL);
    if(!win || !create_keyboard() || !create_quick() || !start_reader(prefs)) {
        MessageBoxW(NULL,tr(UI_START_FAILED),PRODUCT,MB_ICONERROR);
        return 2;
    }
    BOOL dark=TRUE; DwmSetWindowAttribute(win,20,&dark,sizeof dark);
    trayCreated=RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize=sizeof tray;tray.hWnd=win;tray.uID=1;tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    tray.uCallbackMessage=TRAY;tray.hIcon=smallIcon;
    set_tray();SetTimer(win,1,80,NULL);
    if(!inTray || options.show || checkLink) show();
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0) {
        if(msg.message==WM_KEYDOWN && msg.wParam==VK_RETURN && IsChild(win,msg.hwnd)) {
            SendMessageW(msg.hwnd,BM_CLICK,0,0);continue;
        }
        if(!IsDialogMessageW(win,&msg)) {
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    DeleteObject(title);DeleteObject(sub);DeleteObject(body);DeleteObject(medium);DeleteObject(small);DeleteObject(levelFont);
    DestroyIcon(smallIcon);DestroyIcon(icon);CloseHandle(mutex);
    return 0;
}
