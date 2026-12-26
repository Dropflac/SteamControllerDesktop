/* Steam Controller Desktop. Keep the legacy mutex, class and settings key
   so older portable builds cannot race this process for the same device. */
#include "xbus.h"
#include <shellapi.h>
#include <dwmapi.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>

#define PRODUCT L"Steam Controller Desktop"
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
      ID_SETTINGS,ID_BACK,ID_PADS,ID_NOTIFY,ID_CHARGE};
typedef struct {int id,x,y,w,h;const wchar_t *label;} Control;
static const Control controls[]={
    {ID_PAUSE,364,24,106,36,L"Пауза"},
    {ID_MOUSE,22,208,218,42,L"Мышь"},
    {ID_XBOX,252,208,218,42,L"Xbox 360"},
    {ID_SETTINGS,22,268,146,34,L"Настройки"},
    {ID_HIDE,321,268,149,34,L"Скрыть в трей"},
    {ID_BACK,16,16,100,36,L"Назад"},
    {ID_PADS,340,16,136,36,L"Трекпады"},
    {ID_SLOW,311,290,36,32,L"−"},{ID_FAST,420,290,36,32,L"+"},
    {ID_LESS,311,330,36,32,L"−"},{ID_MORE,420,330,36,32,L"+"},
    {ID_INVERT,28,377,436,30,L"Обратная прокрутка"},
    {ID_NOTIFY,28,410,436,30,L"Уведомления о подключении и отключении"},
    {ID_AUTO,28,443,436,30,L"Запускать при входе в Windows"},
    {ID_COPY,16,503,253,37,L"Скопировать диагностику"},
    {ID_EXIT,354,503,122,37,L"Выход"}
};
static HWND win;
static HINSTANCE instance;
static HICON icon,smallIcon;
static HFONT title,sub,body,medium,small,levelFont;
static NOTIFYICONDATAW tray;
static bool inTray,autostart,settings,notifyEnabled;
static LinkMonitor monitor;
static unsigned linkUps,linkDowns;
static bool noticeFailed,checkLink;
static UINT trayCreated;
static int dpi=96;
static Prefs prefs;
static Info view;
static ULONGLONG copied;
static wchar_t command[32768];
static const wchar_t *stateText[]={
    L"Ищу контроллер",L"Ожидание геймпада",L"Управление активно",L"Пауза",
    L"Управление у Steam",L"Рабочий стол заблокирован",L"Нет доступа к HID",
    L"Не удалось переключить режим",L"Windows отклонила ввод",L"Не удалось проверить Steam"
};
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
        MessageBoxW(win,L"Настройка действует до выхода. Windows не смогла сохранить её.",PRODUCT,MB_ICONWARNING);
}
static void load_prefs(void) {
    notifyEnabled=pref(L"LinkNotifications",1)!=0;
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
    else MessageBoxW(win,L"Не удалось изменить автозапуск. Проверьте права и длину пути к программе.",PRODUCT,MB_ICONWARNING);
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
        L"Мышь активна · нет ViGEmBus":L"Мышь активна · ошибка Xbox";
    if(i.state==ACTIVE && i.xbox) {
        if(!i.xReady) return L"Подключаю Xbox 360";
        if(i.tempMouse) return L"Xbox 360 · временная мышь";
        return i.player?L"Xbox 360 · XInput подключён":L"Xbox 360 · отчёты отправляются";
    }
    if(i.state==WAITING && i.puckChannels) return L"Puck найден";
    if(i.state==ACTIVE && prefs.readOnly) return L"Резервный режим";
    if(i.state==LOOKING && i.vendorCount) return L"Нет подходящего канала HID";
    return stateText[i.state];
}
static void detail(wchar_t *buf,size_t len,Info i) {
    const wchar_t *hint=L"Подключите Puck или геймпад к компьютеру.";
    switch(i.state) {
        case ACTIVE:
            if(i.busError) {
                if(i.busStep==BUS_FIND) hint=L"Нажмите «Xbox 360», чтобы открыть страницу драйвера.";
                else {
                    swprintf(buf,len,L"Этап %lu, ошибка %lu. Скопируйте диагностику.",i.busStep,i.busError);
                    return;
                }
            } else if(i.xbox) {
                if(!i.xReady) hint=L"Windows настраивает виртуальный контроллер…";
                else if(i.tempMouse) hint=L"Отпустите R5, чтобы продолжить игру.";
                else if(i.neutral) hint=L"Отпустите кнопки и курки для передачи ввода.";
                else if(i.player) {
                    swprintf(buf,len,L"%ls   /   Игрок %d   /   Удерживайте R5 для мыши",transport(i.pid),i.player);
                    return;
                } else hint=L"Проверьте геймпад в Windows через joy.cpl.";
            } else if(prefs.readOnly) hint=L"Штатная мышь не отключена. Возможен двойной ввод.";
            else if((i.pid==PUCK || i.pid==NEREID) && i.mi>=2) {
                swprintf(buf,len,L"%ls   /   Канал %d   /   Двигайте пальцем по трекпаду",transport(i.pid),i.mi-1);
                return;
            } else {
                swprintf(buf,len,L"%ls   /   Двигайте пальцем по правому трекпаду",transport(i.pid));
                return;
            }
            break;
        case WAITING:hint=L"Включите геймпад. Жду сигнал от контроллера.";break;
        case LOCKED:hint=L"После разблокировки управление возобновится.";break;
        case STEAM:hint=L"Полностью выйдите из Steam для возврата управления.";break;
        case PAUSE:hint=L"Нажмите «Включить», чтобы вернуть управление.";break;
        case NOACCESS:hint=L"Закройте другие программы управления геймпадом.";break;
        case FEATURE_ERR:hint=L"Резервный режим в трее доступен только для мыши.";break;
        case INPUT_ERR:hint=L"Вернитесь в обычное окно рабочего стола.";break;
        case PROBE_ERR:hint=L"Повторная проверка начнётся автоматически.";break;
        case LOOKING:if(i.vendorCount) hint=L"Переподключите приёмник и проверьте диагностику.";break;
    }
    swprintf(buf,len,L"%ls",hint);
}
static const wchar_t *charge_state(Info i) {
    switch(i.battery.state) {
        case CHARGING:return L"Заряжается";
        case CHARGED:return L"Зарядка завершена";
        case ON_BATTERY:return i.battery.percent<=15?L"Низкий заряд":L"От батареи";
        default:
            if(i.state==PAUSE || i.state==LOCKED) return L"Обновление на паузе";
            return i.pid?L"Ожидаем данные":L"Нет данных";
    }
}
static void charge_text(wchar_t *buf,size_t count,Info i) {
    if(i.battery.state)
        swprintf(buf,count,L"Заряд геймпада %u%% · %ls",(unsigned)i.battery.percent,charge_state(i));
    else swprintf(buf,count,L"Заряд геймпада · %ls",charge_state(i));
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
    if(!copied) MessageBoxW(win,data,L"Диагностика Steam Controller Desktop",MB_OK);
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
    label(dc,L"Удерживайте R5 для мыши без отключения Xbox",medium,ACCENT,43,306,447,30,DT_LEFT);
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
    COLORREF tint=!valid?SOFT:i.battery.state==ON_BATTERY && pct<=15?ERROR_COLOR:ACCENT;
    wchar_t text[12]=L"—";
    if(valid) swprintf(text,ARRAYSIZE(text),L"%d%%",pct);
    block(dc,0,0,448,108,16,PANEL);
    label(dc,L"Заряд геймпада",medium,INK,20,13,200,24,DT_LEFT);
    label(dc,charge_state(i),body,tint,213,13,215,24,DT_RIGHT);
    label(dc,text,levelFont,valid?INK:SOFT,18,37,129,56,DT_LEFT);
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
            swprintf(text,ARRAYSIZE(text),L"Подключён · %ls",transport(i.pid));
        else if(i.state==WAITING && i.puckChannels) wcscpy(text,L"Puck найден · включите геймпад");
        else if(i.state==LOOKING && !i.vendorCount) wcscpy(text,L"Подключите Puck или геймпад");
        else swprintf(text,ARRAYSIZE(text),L"%ls",headline(i));
        COLORREF color=status_color(i);
        block(dc,79,53,8,8,4,color);
        label(dc,text,small,color,94,44,266,25,DT_LEFT);
        if(!i.xbox && !prefs.readOnly)
            label(dc,L"X  ·  Клавиатура",small,SOFT,165,268,162,34,DT_CENTER);
        return;
    }
    label(dc,L"Настройки",sub,INK,125,16,207,36,DT_CENTER);
    if(i.state==ACTIVE && !i.xbox && !i.busError && !prefs.readOnly)
        wcscpy(text,L"Смена режима · удерживайте L4 + R4 в течение 1,2 с");
    label(dc,text,small,SOFT,18,57,456,24,DT_CENTER);
    block(dc,16,88,460,175,13,PANEL);
    if(i.xbox && !i.tempMouse) {
        POINT before;
        SetViewportOrgEx(dc,-px(20),-px(79),&before);
        paint_xbox(dc,i.pad);
        SetViewportOrgEx(dc,before.x,before.y,NULL);
    } else {
        const wchar_t *keys[]={L"Правый трекпад или стик",L"RT, A, клик правым трекпадом",
            L"LT или B",L"Левый трекпад",L"Клик левым трекпадом",L"LB / RB"};
        const wchar_t *values[]={prefs.cfg.directRight?L"Курсор без инерции":L"Курсор",L"Левая кнопка",L"Правая кнопка",
            L"Прокрутка",L"Средняя кнопка",L"Назад / вперёд"};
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
        label(dc,j?L"Скорость прокрутки":L"Скорость курсора",medium,INK,36,y,169,32,DT_LEFT);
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
        label(dc,c->label,body,down?ACCENT:INK,8,0,c->w-62,c->h,DT_LEFT);
        block(dc,c->w-42,5,40,21,11,on?ACCENT:RGB(71,88,107));
        block(dc,c->w-(on?21:39),8,15,15,8,on?BG:INK);
    } else {
        const wchar_t *txt=c->label;
        if(id==ID_BACK) txt=L"‹   Назад";
        if(id==ID_PADS) txt=L"Трекпады  ▾";
        if(id==ID_SETTINGS) txt=L"Настройки   ›";
        if(id==ID_PAUSE && prefs.paused) txt=L"Включить";
        if(id==ID_COPY && copied) txt=L"Скопировано";
        bool primary=(id==ID_XBOX && view.xbox) || (id==ID_MOUSE && !view.xbox) ||
            (id==ID_PAUSE && prefs.paused);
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
    return id==ID_BACK || id==ID_PADS || id==ID_AUTO || id==ID_NOTIFY ||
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
    wchar_t battery[80];
    charge_text(battery,ARRAYSIZE(battery),view);
    swprintf(tray.szTip,ARRAYSIZE(tray.szTip),PRODUCT L"\n%ls\n%ls",headline(view),battery);
    if(inTray && Shell_NotifyIconW(NIM_MODIFY,&tray)) return;
    inTray=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
}
static HWND notice;
static bool noticeUp;
static wchar_t noticeDetail[90];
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
            label(dc,noticeUp?L"Геймпад подключён":L"Геймпад отключён",sub,
                  noticeUp?ACCENT:ERROR_COLOR,70,10,274,31,DT_LEFT);
            label(dc,noticeDetail,small,SOFT,70,41,276,24,DT_LEFT);
            EndPaint(h,&ps);
            return 0;
        }
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static bool show_notice(bool up) {
    if(!notice) {
        WNDCLASSW wc={.hInstance=instance,.lpfnWndProc=notice_proc,.lpszClassName=L"SCD.LinkNotice"};
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
        notice=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT,
            wc.lpszClassName,PRODUCT L" · Связь",WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
        if(!notice || !SetLayeredWindowAttributes(notice,0,250,LWA_ALPHA)) return false;
    }
    noticeUp=up;
    if(up) swprintf(noticeDetail,ARRAYSIZE(noticeDetail),L"Steam Controller · %ls",transport(view.pid));
    else wcscpy(noticeDetail,L"Steam Controller");
    RECT work;
    if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)) return false;
    int w=px(340),h=px(78);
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
    noticeFailed=!show_notice(up);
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
static void refresh(void) {
    Info i=snapshot();
    bool wasOpen=view.keys.open;
    bool keyboardChanged=memcmp(&view.keys,&i.keys,sizeof i.keys)!=0;
    bool modeChanged=view.xbox!=i.xbox;
    bool chargeChanged=view.battery.state!=i.battery.state || view.battery.percent!=i.battery.percent;
    bool trayChanged=chargeChanged || modeChanged || view.busError!=i.busError || view.xReady!=i.xReady ||
        view.tempMouse!=i.tempMouse || i.player!=view.player || i.state!=view.state || i.pid!=view.pid || i.puckChannels!=view.puckChannels;
    bool changed=trayChanged || i.vendorCount!=view.vendorCount || (settings && (view.neutral!=i.neutral || memcmp(&i.pad,&view.pad,sizeof i.pad) ||
         i.padR!=view.padR || i.padL!=view.padL || i.stick!=view.stick ||
        view.held!=i.held || i.mi!=view.mi));
    view=i;
    if(keyboardChanged) update_keyboard(wasOpen);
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
    if(changed && IsWindowVisible(win)) InvalidateRect(win,NULL,FALSE);
    if(copied && GetTickCount64()>=copied) {
        copied=0; InvalidateRect(GetDlgItem(win,ID_COPY),NULL,FALSE);
    }
}
static void popup(bool pads);
static void action(int id) {
    bool reopen=false;
    switch(id) {
        case ID_MOUSE: select_mode(false);return;
        case ID_XBOX:
            if(prefs.readOnly) {
                MessageBoxW(win,L"Сначала отключите резервный режим в меню диагностики в трее.",
                    L"Xbox 360",MB_ICONINFORMATION);return;
            }
            if(!bus_present()) {
                if(MessageBoxW(win,L"Для режима Xbox 360 нужен драйвер ViGEmBus.\n"
                    L"Поддержка проекта прекращена. Последний установщик 1.22.0 не содержит автообновлятора.\n\n"
                    L"Открыть официальную страницу выпуска в браузере? После установки нажмите «Xbox 360» ещё раз.",
                    L"ViGEmBus не найден",MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)==IDYES) {
                    if((INT_PTR)ShellExecuteW(win,L"open",
                        L"https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0",NULL,NULL,SW_SHOWNORMAL)<=32)
                        MessageBoxW(win,L"Не удалось открыть браузер. Ссылка есть в README_RU.txt.",PRODUCT,MB_ICONWARNING);
                }
                return;
            }
            select_mode(true);return;
        case ID_SETTINGS: show();page(true);return;
        case ID_BACK: page(false);return;
        case ID_PADS: popup(true);return;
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
            SetWindowTextW(GetDlgItem(win,ID_PAUSE),prefs.paused?L"Включить":L"Пауза");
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
                L"Включить управление без команд геймпаду до выхода из программы?\n\n"
                L"Используйте этот режим, только если штатная мышь не работает. "
                L"Иначе клики и движения могут дублироваться.",
                L"Резервный режим",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES) return;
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
    AppendMenuW(menu,MF_STRING|(prefs.cfg.directRight?MF_CHECKED:0),ID_DIRECT,L"Правый трекпад как в SteamlessController");
    AppendMenuW(menu,MF_STRING|(!prefs.noTicks?MF_CHECKED:0),ID_TICKS,L"Отклик правого трекпада через Puck");
    HMENU clicks=CreatePopupMenu();
    if(clicks) {
        AppendMenuW(clicks,MF_STRING,ID_CLICK_SOFT,L"Мягкий");
        AppendMenuW(clicks,MF_STRING,ID_CLICK_CLEAR,L"Отчётливый");
        AppendMenuW(clicks,MF_STRING,ID_CLICK_STRONG,L"Сильный");
        AppendMenuW(clicks,MF_STRING,ID_CLICK_SINGLE,L"Одиночный (только нажатие)");
        CheckMenuRadioItem(clicks,ID_CLICK_SOFT,ID_CLICK_SINGLE,
                           ID_CLICK_SOFT+prefs.pressPulse-CLICK_SOFT,MF_BYCOMMAND);
        if(!AppendMenuW(menu,MF_POPUP|((prefs.noTicks || prefs.cfg.directRight)?MF_GRAYED:0),
                        (UINT_PTR)clicks,L"Щелчок правого трекпада")) DestroyMenu(clicks);
    }
    AppendMenuW(menu,MF_STRING|(!prefs.noScrollTicks?MF_CHECKED:0),ID_SCROLL_TICKS,L"Отклик левого трекпада при прокрутке");
    AppendMenuW(menu,MF_STRING|(prefs.cfg.directRight?MF_GRAYED:!prefs.cfg.noGlide?MF_CHECKED:0),ID_GLIDE,L"Инерция правого трекпада");
    AppendMenuW(menu,MF_STRING|(!prefs.cfg.noScrollGlide?MF_CHECKED:0),ID_SCROLL_GLIDE,L"Инерция прокрутки левого трекпада");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,ID_RESET,L"Сбросить скорость и прокрутку");
    return menu;
}
static void popup(bool pads) {
    HMENU menu=pads?pad_menu():CreatePopupMenu();
    if(!menu) return;
    POINT point;
    if(pads) {
        RECT r;GetWindowRect(GetDlgItem(win,ID_PADS),&r);
        point=(POINT){r.left,r.bottom};
    } else {
        GetCursorPos(&point);
        wchar_t text[80];charge_text(text,ARRAYSIZE(text),view);
        AppendMenuW(menu,MF_STRING,ID_SHOW,L"Открыть " PRODUCT);
        SetMenuDefaultItem(menu,ID_SHOW,FALSE);
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,text);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING|(!view.xbox?MF_CHECKED:0),ID_MOUSE,L"Мышь");
        AppendMenuW(menu,MF_STRING|(view.xbox?MF_CHECKED:0),ID_XBOX,L"Xbox 360");
        AppendMenuW(menu,MF_STRING,ID_PAUSE,prefs.paused?L"Включить":L"Пауза");
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING,ID_SETTINGS,L"Настройки");
        HMENU options=pad_menu();
        if(options && !AppendMenuW(menu,MF_POPUP,(UINT_PTR)options,L"Трекпады")) DestroyMenu(options);
        HMENU tools=CreatePopupMenu();
        if(tools) {
            AppendMenuW(tools,MF_STRING,ID_RETRY,L"Найти контроллер заново");
            AppendMenuW(tools,MF_STRING,ID_COPY,L"Скопировать диагностику");
            AppendMenuW(tools,MF_STRING|(prefs.readOnly?MF_CHECKED:0),ID_PASSIVE,L"Резервный режим");
            if(!AppendMenuW(menu,MF_POPUP,(UINT_PTR)tools,L"Диагностика")) DestroyMenu(tools);
        }
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
        AppendMenuW(menu,MF_STRING,ID_EXIT,L"Выход");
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
                if(!CreateWindowExW(0,L"BUTTON",c->label,style,
                    px(c->x),px(c->y),px(c->w),px(c->h),h,(HMENU)(INT_PTR)c->id,instance,NULL)) return -1;
            }
            if(!CreateWindowExW(0,L"STATIC",L"Заряд геймпада",WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,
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
            else if(lp==WM_RBUTTONUP) popup(false);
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
            if(keyboardWindow) DestroyWindow(keyboardWindow);
            if(notice) DestroyWindow(notice);
            KillTimer(h,1);
            if(inTray) Shell_NotifyIconW(NIM_DELETE,&tray);
            stop_reader();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE prev,LPWSTR args,int showCmd) {
    (void)prev;(void)showCmd;
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\PuckMouse.Desktop.01");
    if(!mutex) return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND h=FindWindowW(CLASS_NAME,NULL);
        if(h) {
            wchar_t name[80]={0};
            GetWindowTextW(h,name,ARRAYSIZE(name));
            PostMessageW(h,SHOWME,0,0);
            if(!wcsstr(name,VERSION))
                MessageBoxW(NULL,L"Закройте предыдущую версию через «Выход» и снова запустите новую.",
                    PRODUCT,MB_ICONINFORMATION);
        }
        CloseHandle(mutex);return 0;
    }
    instance=app;load_prefs();
    checkLink=!_wcsicmp(args,L"--check-link");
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
    if(!win || !create_keyboard() || !start_reader(prefs)) {
        MessageBoxW(NULL,L"Не удалось запустить Steam Controller Desktop.",PRODUCT,MB_ICONERROR);
        return 2;
    }
    BOOL dark=TRUE; DwmSetWindowAttribute(win,20,&dark,sizeof dark);
    trayCreated=RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize=sizeof tray;tray.hWnd=win;tray.uID=1;tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    tray.uCallbackMessage=TRAY;tray.hIcon=smallIcon;
    set_tray();SetTimer(win,1,80,NULL);
    if(!inTray || !_wcsicmp(args,L"--show") || checkLink) show();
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
