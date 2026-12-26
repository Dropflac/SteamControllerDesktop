/* Read-only native Windows probe for Steam Controller Desktop. No output to controller,
   virtual device creation, remapping, input injection, clipboard or files.
   Usage: PuckProbe.exe [0..120 seconds, default 5] [--xinput] */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <tlhelp32.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../src/core.h"

enum { LIMIT=16 };
typedef struct {
    unsigned frames,transitions,rightTouch,leftTouch;
    uint32_t previous,seen,down,up;
    int current[6],lo[6],hi[6],rxLo,rxHi,ryLo,ryHi,scrollLo,scrollHi;
} Stats;
typedef struct {
    HANDLE handle;
    OVERLAPPED ov;
    BYTE data[MAX_REPORT];
    DWORD size;
    int mi,pid,live;
    unsigned counts[256],minSize[256],maxSize[256],edges;
    Stats stats;
    bool pending;
} Endpoint;
static Endpoint ports[LIMIT];
static unsigned nPorts,nValve,nCandidates;
static Stats xp[4];
static int connected[4]={-1,-1,-1,-1};
static ULONGLONG started;
static unsigned time_ms(void) {return (unsigned)(GetTickCount64()-started);}
static void limits(int *lo,int *hi,int v,bool first) {
    if(first || v<*lo) *lo=v;
    if(first || v>*hi) *hi=v;
}
static void add(Stats *t,Sample s) {
    uint32_t b=s.buttons;
    if(t->frames && b!=t->previous) {
        t->transitions++;
        t->down|=b&~t->previous; t->up|=t->previous&~b;
    }
    t->previous=b; t->seen|=b;
    int axes[]={s.lx,s.ly,s.stickX,s.stickY,s.lt,s.rt};
    for(int j=0;j<6;j++) {
        t->current[j]=axes[j];
        limits(t->lo+j,t->hi+j,axes[j],!t->frames);
    }
    t->frames++;
    if(b&PAD_R) {
        limits(&t->rxLo,&t->rxHi,s.rightX,!t->rightTouch);
        limits(&t->ryLo,&t->ryHi,s.rightY,!t->rightTouch);
        t->rightTouch++;
    }
    if(b&PAD_L) {
        limits(&t->scrollLo,&t->scrollHi,s.leftY,!t->leftTouch);
        t->leftTouch++;
    }
}
static void print_stats(const char *type,unsigned channel,const Stats *t) {
    if(!t->frames) return;
    printf("%6ums %s[%u] samples=%u changes=%u now=%08X seen=%08X down=%08X up=%08X",
        time_ms(),type,channel,t->frames,t->transitions,(unsigned)t->previous,
        (unsigned)t->seen,(unsigned)t->down,(unsigned)t->up);
    const char *names[]={"LX","LY","RX","RY","LT","RT"};
    for(int j=0;j<6;j++) printf(" %s=%d..%d",names[j],t->lo[j],t->hi[j]);
    printf(" currentAxes=%d,%d,%d,%d,%d,%d",t->current[0],t->current[1],t->current[2],
        t->current[3],t->current[4],t->current[5]);
    if(t->rightTouch) printf(" rightPad=%u x=%d..%d y=%d..%d",t->rightTouch,t->rxLo,t->rxHi,t->ryLo,t->ryHi);
    if(t->leftTouch) printf(" leftPad=%u y=%d..%d",t->leftTouch,t->scrollLo,t->scrollHi);
    putchar('\n');
}
static int desktop(HDESK d) {
    wchar_t name[128]; DWORD used;
    return !d || !GetUserObjectInformationW(d,UOI_NAME,name,sizeof name,&used) ?
        -1 : !_wcsicmp(name,L"Default");
}
static void environment(void) {
    DWORD session=0,other;
    int steam=-1,pm=-1;
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    PROCESSENTRY32W e={0};e.dwSize=sizeof e;
    if(h!=INVALID_HANDLE_VALUE) {
        if(ProcessIdToSessionId(GetCurrentProcessId(),&session) && Process32FirstW(h,&e)) {
            steam=pm=0;
            do {
                bool s=!_wcsicmp(e.szExeFile,L"steam.exe");
                bool p=!_wcsicmp(e.szExeFile,L"SteamControllerDesktop.exe") || !_wcsicmp(e.szExeFile,L"PuckMouse.exe");
                if((s||p) && ProcessIdToSessionId(e.th32ProcessID,&other) && other==session) {
                    if(s) steam++;
                    if(p) pm++;
                }
            } while(Process32NextW(h,&e));
        }
        CloseHandle(h);
    }
    HDESK d=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    printf("SteamProcesses=%d DesktopAppProcesses=%d threadDesktopDefault=%d inputDesktopDefault=%d (-1=unknown)\n",
        steam,pm,desktop(GetThreadDesktop(GetCurrentThreadId())),desktop(d));
    if(d) CloseDesktop(d);
}
static int mi_of(const wchar_t *path) {
    for(const wchar_t *p=path;*p;p++) if(!_wcsnicmp(p,L"&mi_",4)) {
        wchar_t *end;
        long v=wcstol(p+4,&end,16);
        return (end==p+6 && v>=0 && v<=255)?(int)v:-2;
    }
    return -1;
}
static bool attr(HANDLE h,HIDD_ATTRIBUTES *a,HIDP_CAPS *c) {
    a->Size=sizeof *a;
    if(!HidD_GetAttributes(h,a)||!supported(a->VendorID,a->ProductID)) return false;
    PHIDP_PREPARSED_DATA pp;
    if(!HidD_GetPreparsedData(h,&pp)) return false;
    NTSTATUS st=HidP_GetCaps(pp,c);
    HidD_FreePreparsedData(pp);
    return st==HIDP_STATUS_SUCCESS;
}
static void end_read(Endpoint *s) {
    if(s->pending) {
        DWORD ignored;
        CancelIoEx(s->handle,&s->ov);
        GetOverlappedResult(s->handle,&s->ov,&ignored,TRUE);
        s->pending=false;
    }
    if(s->handle) CloseHandle(s->handle);
    if(s->ov.hEvent) CloseHandle(s->ov.hEvent);
    s->handle=s->ov.hEvent=NULL;
    s->live=0;
}
static bool next_read(Endpoint *s) {
    HANDLE e=s->ov.hEvent;
    ZeroMemory(&s->ov,sizeof s->ov);
    s->ov.hEvent=e;ResetEvent(e);
    DWORD moved=0;
    BOOL ok=ReadFile(s->handle,s->data,s->size,&moved,&s->ov);
    if(!ok && GetLastError()!=ERROR_IO_PENDING) return false;
    s->pending=true;
    if(ok) SetEvent(e);
    return true;
}
static void inspect(const wchar_t *path,bool read) {
    const DWORD share=FILE_SHARE_READ|FILE_SHARE_WRITE;
    HANDLE h=CreateFileW(path,0,share,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE) return;
    HIDD_ATTRIBUTES a={0};HIDP_CAPS c={0};
    bool ok=attr(h,&a,&c);
    CloseHandle(h);
    if(!ok) return;
    int mi=mi_of(path);
    bool use=matches(a.VendorID,a.ProductID,c.UsagePage,c.Usage,mi,c.InputReportByteLength);
    nValve++;
    printf("VID=%04X PID=%04X MI=%d page=%04X usage=%04X in=%u out=%u feature=%u eligible=%d",
        a.VendorID,a.ProductID,mi,c.UsagePage,c.Usage,c.InputReportByteLength,c.OutputReportByteLength,
        c.FeatureReportByteLength,(int)use);
    if(use) nCandidates++;
    if(!use || !read || nPorts==LIMIT) { putchar('\n');return; }
    h=CreateFileW(path,GENERIC_READ,share,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
    if(h==INVALID_HANDLE_VALUE){printf(" openError=%lu\n",GetLastError());return;}
    if(!attr(h,&a,&c) || !matches(a.VendorID,a.ProductID,c.UsagePage,c.Usage,mi,c.InputReportByteLength)) {
        CloseHandle(h);puts(" identityChanged");return;
    }
    Endpoint *s=ports+nPorts;
    s->handle=h;s->pid=a.ProductID;s->mi=mi;s->size=c.InputReportByteLength;
    s->ov.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!s->ov.hEvent || !next_read(s)) {
        printf(" startError=%lu\n",GetLastError());end_read(s);return;
    }
    s->live=1;printf(" HID[%u]\n",nPorts++);
}
static bool enumerate(bool read) {
    GUID g; HidD_GetHidGuid(&g);
    HDEVINFO devices=SetupDiGetClassDevsW(&g,NULL,NULL,DIGCF_DEVICEINTERFACE|DIGCF_PRESENT);
    if(devices==INVALID_HANDLE_VALUE) {printf("SetupDiError=%lu\n",GetLastError());return false;}
    SP_DEVICE_INTERFACE_DATA iface={0};iface.cbSize=sizeof iface;
    for(DWORD j=0;SetupDiEnumDeviceInterfaces(devices,NULL,&g,j,&iface);j++) {
        DWORD n=0;
        SetupDiGetDeviceInterfaceDetailW(devices,&iface,NULL,0,&n,NULL);
        if(n<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)||n>65536) continue;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W d=malloc(n);
        if(!d) break;
        d->cbSize=sizeof *d;
        if(SetupDiGetDeviceInterfaceDetailW(devices,&iface,d,n,NULL,NULL)) inspect(d->DevicePath,read);
        free(d);
    }
    SetupDiDestroyDeviceInfoList(devices);
    printf("ValveCollections=%u eligible=%u open=%u\n",nValve,nCandidates,nPorts);
    return true;
}
static void receive(unsigned index) {
    Endpoint *s=ports+index;
    DWORD n=0;
    BOOL ok=GetOverlappedResult(s->handle,&s->ov,&n,FALSE);
    DWORD err=ok?0:GetLastError();
    if(err==ERROR_IO_INCOMPLETE) return;
    s->pending=false;
    if(!ok || !n || n>s->size) {
        printf("%6ums HID[%u] readError=%lu bytes=%lu\n",time_ms(),index,err,n);
        print_stats("HID-end",index,&s->stats);
        end_read(s);return;
    }
    unsigned id=s->data[0];
    if(!s->counts[id]++) {
        printf("%6ums HID[%u] newID=0x%02X length=%lu\n",time_ms(),index,id,n);
        s->minSize[id]=n;
    }
    if(n<s->minSize[id]) s->minSize[id]=n;
    if(n>s->maxSize[id]) s->maxSize[id]=n;
    if((id==0x79||id==0x46)&&n>=2) {
        s->edges++;
        printf("%6ums HID[%u] edge=%u\n",time_ms(),index,s->data[1]);
    }
    Sample v;
    Battery battery;
    if(decode_battery(s->data,n,&battery))
        printf("%6ums HID[%u] battery=%u%% chargeState=%u\n",time_ms(),index,
               (unsigned)battery.percent,(unsigned)battery.state);
    if(decode(s->data,n,&v)) add(&s->stats,v);
    if(!next_read(s)) {
        printf("%6ums HID[%u] rearmError=%lu\n",time_ms(),index,GetLastError());
        print_stats("HID-end",index,&s->stats);
        end_read(s);
    }
}
static void xinput(void) {
    for(unsigned j=0;j<4;j++) {
        XINPUT_STATE s;
        DWORD err=XInputGetState(j,&s);
        int on=err==ERROR_SUCCESS;
        if(connected[j]!=on) {
            /* A slot can be reused by an unrelated controller. Close this
               sample interval once, then discard its axes and button masks. */
            if(!on) print_stats("XI-end",j,&xp[j]);
            xp[j]=(Stats){0};
            printf("%6ums XI[%u] connected=%d status=%lu\n",time_ms(),j,on,err);
        }
        connected[j]=on;
        if(on) {
            XINPUT_GAMEPAD b=s.Gamepad;
            add(&xp[j],(Sample){.buttons=b.wButtons,.lt=b.bLeftTrigger,.rt=b.bRightTrigger,
                .lx=b.sThumbLX,.ly=b.sThumbLY,.stickX=b.sThumbRX,.stickY=b.sThumbRY});
        }
    }
}
static void show(void) {
    for(unsigned j=0;j<nPorts;j++) if(ports[j].live) print_stats("HID",j,&ports[j].stats);
    for(unsigned j=0;j<4;j++) print_stats("XI",j,&xp[j]);
}
int main(int argc,char **argv) {
    int seconds=5;
    bool watch=false,timed=false;
    for(int j=1;j<argc;j++) {
        if(!strcmp(argv[j],"--xinput")) {watch=true;continue;}
        char *end;
        long n=strtol(argv[j],&end,10);
        if(timed||end==argv[j]||*end||n<0||n>120) {
            fputs("Usage: PuckProbe.exe [0..120] [--xinput]\n",stderr);return 64;
        }
        seconds=(int)n;timed=true;
    }
    setvbuf(stdout,NULL,_IONBF,0);
    printf("PuckProbe 1.2 read-only, duration=%d, XInput=%d (zero-based slots)\n",seconds,(int)watch);
    environment();
    if(!enumerate(seconds>0)) return 4;
    started=GetTickCount64();
    unsigned resume=0,log=1000,stop=seconds*1000u;
    if(!seconds && watch) xinput();
    bool failed=false;
    while(time_ms()<stop) {
        unsigned now=time_ms();
        if(watch && now>=resume) { xinput();resume=now+15; }
        if(now>=log) {show();log=now+1000;}
        HANDLE events[LIMIT];unsigned map[LIMIT]; unsigned m=0;
        for(unsigned j=0;j<nPorts;j++) if(ports[j].live) {
            events[m]=ports[j].ov.hEvent;map[m++]=j;
        }
        if(!m && !watch) break;
        if(!m) {Sleep(12);continue;}
        DWORD k=WaitForMultipleObjects(m,events,FALSE,watch?12:100);
        if(k==WAIT_TIMEOUT) continue;
        if(k==WAIT_FAILED || k>=m) {printf("waitError=%lu\n",GetLastError());failed=true;break;}
        receive(map[k]);
    }
    show();
    unsigned frames=0;
    for(unsigned j=0;j<nPorts;j++) {
        Endpoint *s=ports+j;
        end_read(s);
        frames+=s->stats.frames;
        printf("HID[%u] PID=%04X MI=%d states=%u edges=%u reports",j,s->pid,s->mi,s->stats.frames,s->edges);
        for(unsigned id=0;id<256;id++) if(s->counts[id])
            printf(" %02X:%u(%u..%uB)",id,s->counts[id],s->minSize[id],s->maxSize[id]);
        putchar('\n');
    }
    printf("ElapsedMs=%u decoded=%u\n",time_ms(),frames);
    return failed?4:!nCandidates?2:(seconds && !frames)?3:0;
}
