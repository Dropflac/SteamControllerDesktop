#include "xbus.h"
#include <ViGEm/km/BusShared.h>
#include <assert.h>
#include <stdio.h>
enum { LIST=1, DEVICE=2, COMPLETE=3, WAIT_EVT=4 };
static int entities[5];
#define H(i) ((HANDLE)&entities[i])
static struct {
    DWORD count,listErr,openErr,failEvent,versionErr,waitErr,submitErr,waitCompleteErr;
    DWORD occupied,owned,lastError,player,playerError,errIndex,plugCount,submits,added,unplugged,queries,polled;
    DWORD asyncCode,asyncErr,asyncCancelCount,waitCancelCount,events,asyncWait;
    bool waitDone,waitCanceled,asyncCanceled,asyncRace;
    OVERLAPPED *asyncOp,*pendingWait;
    int refs[5],r;
    PadReport reports[200];
} m;
static DWORD scenarios;
static void check_empty(void){
    for(int i=1;i<=4;i++)assert(!m.refs[i]);
    assert(!m.owned&&!m.pendingWait&&!m.asyncOp);
}
static void reset(void){
    check_empty();
    memset(&m,0,sizeof m);
    m.count=1;m.player=1;
}
static void finish(Xbox *b,const char *label){
    bus_close(b);
    assert(m.added==m.unplugged);
    assert(!b->number&&!b->player&&!b->ready&&!b->pending&&!b->device);
    bus_close(b);
    check_empty();
    printf("ok %02d %s\n",++scenarios,label);
}
static BOOL fail(DWORD e){m.lastError=e;return FALSE;}
DWORD GetLastError(void){return m.lastError;}
HDEVINFO SetupDiGetClassDevsW(const int*g,void*x,void*y,DWORD flags){
    assert(g&& !x&&!y&&flags==3);
    if(m.listErr){fail(m.listErr);return INVALID_HANDLE_VALUE;}
    assert(!m.refs[LIST]++);return H(LIST);
}
BOOL SetupDiEnumDeviceInterfaces(HDEVINFO l,void*x,const int*g,DWORD n,SP_DEVICE_INTERFACE_DATA*i){
    assert(l==H(LIST)&&!x&&g&&i->cbSize==sizeof *i);
    return n<m.count;
}
BOOL SetupDiDestroyDeviceInfoList(HDEVINFO l){
    assert(l==H(LIST)&&m.refs[LIST]--==1);return TRUE;
}
BOOL SetupDiGetDeviceInterfaceDetailW(HDEVINFO l,SP_DEVICE_INTERFACE_DATA*i,PSP_DEVICE_INTERFACE_DETAIL_DATA_W p,DWORD n,DWORD*req,void*x){
    assert(l==H(LIST)&&i&&!x);
    if(!p){assert(req&&!n);*req=sizeof *p;return fail(122);}
    assert(p->cbSize==sizeof *p&&n==sizeof *p&&!req);
    strcpy(p->DevicePath,"bus");return TRUE;
}
HANDLE CreateFileW(const char *path,DWORD access,DWORD share,void*sec,DWORD mode,DWORD flags,HANDLE tpl){
    assert(!strcmp(path,"bus")&&access==3&&share==3&&!sec&&mode==3&&(flags&FILE_FLAG_OVERLAPPED)&&!tpl);
    if(m.openErr){fail(m.openErr);return INVALID_HANDLE_VALUE;}
    assert(!m.refs[DEVICE]++);return H(DEVICE);
}
HANDLE CreateEventW(void*x,BOOL manual,BOOL initial,void*y){
    assert(!x&&manual&&!initial&&!y);
    if(++m.events==m.failEvent){fail(ERROR_OUTOFMEMORY);return NULL;}
    int id=m.refs[COMPLETE]?WAIT_EVT:COMPLETE;
    assert(!m.refs[id]++);return H(id);
}
BOOL CloseHandle(HANDLE h){
    int i=(int*)h-entities;assert(i>=2&&i<=4&&m.refs[i]--==1);
    assert(!m.pendingWait&&!m.asyncOp);
    return TRUE;
}
BOOL ResetEvent(HANDLE h){assert(h==H(COMPLETE)&&!m.asyncOp);return TRUE;}
DWORD XInputGetState(DWORD p,XINPUT_STATE*s){assert(p==m.player&&p<4&&s);m.polled++;return m.playerError;}
BOOL DeviceIoControl(HANDLE h,DWORD code,void*d,DWORD n,void*out,DWORD no,DWORD*moved,OVERLAPPED*op){
    assert(h==H(DEVICE)&&m.refs[DEVICE]&&d&&op&&moved);
    assert(n==*(DWORD*)d&&n>=8);
    assert(op->hEvent==(code==IOCTL_VIGEM_WAIT_DEVICE_READY?H(WAIT_EVT):H(COMPLETE)));
    if(code==IOCTL_XUSB_GET_USER_INDEX){assert(out==d&&n==no);}
    else assert(!out&&!no);
    DWORD serial=0;memcpy(&serial,(BYTE*)d+4,4);
    if(code!=IOCTL_VIGEM_CHECK_VERSION&&code!=IOCTL_VIGEM_PLUGIN_TARGET)assert(serial&&serial==m.owned);
    bool queued=code==m.asyncCode;
    if(queued) {
        assert(!m.asyncOp);
        m.asyncOp=op;m.asyncCanceled=false;
        if(m.asyncErr||(m.asyncWait==WAIT_TIMEOUT&&!m.asyncRace))return fail(ERROR_IO_PENDING);
    }
    switch(code){
    case IOCTL_VIGEM_CHECK_VERSION:assert(n==8&&serial==VIGEM_COMMON_VERSION);if(m.versionErr)return fail(m.versionErr);break;
    case IOCTL_VIGEM_PLUGIN_TARGET:{
        VIGEM_PLUGIN_TARGET*v=d;assert(n==16&&v->TargetType==Xbox360Wired&&v->VendorId==0x045e&&v->ProductId==0x028e);
        assert(serial>0&&serial<=16&&!m.owned);m.plugCount++;
        if(m.occupied&(1u<<(serial-1)))return fail(ERROR_BUSY);
        m.owned=serial;m.added++;break;
    }
    case IOCTL_VIGEM_WAIT_DEVICE_READY:
        assert(n==8&&!m.pendingWait);
        if(m.waitErr==ERROR_IO_PENDING) {m.pendingWait=op;m.waitCanceled=false;}
        if(m.waitErr)return fail(m.waitErr);
        break;
    case IOCTL_XUSB_SUBMIT_REPORT:{
        assert(n==20&&!m.pendingWait);
        m.submits++;
        if(m.submitErr)return fail(m.submitErr);
        XUSB_SUBMIT_REPORT*v=d;assert(m.r<200);memcpy(m.reports+m.r++,&v->Report,12);
        break;
    }
    case IOCTL_XUSB_GET_USER_INDEX:{
        XUSB_GET_USER_INDEX*v=d;assert(n==12&&v->UserIndex==UINT32_MAX);
        m.queries++;if(m.errIndex)return fail(m.errIndex);
        *moved=n;v->UserIndex=m.player;break;
    }
    case IOCTL_VIGEM_UNPLUG_TARGET:assert(n==8&&!m.pendingWait);m.owned=0;m.unplugged++;break;
    default:assert(0);
    }
    return queued?fail(ERROR_IO_PENDING):TRUE;
}
BOOL CancelIoEx(HANDLE h,OVERLAPPED*op){
    assert(h==H(DEVICE)&&op);
    if(op==m.pendingWait){m.waitCanceled=true;m.waitCancelCount++;}
    else {assert(op==m.asyncOp);m.asyncCanceled=true;m.asyncCancelCount++;}
    return TRUE;
}
BOOL GetOverlappedResult(HANDLE h,OVERLAPPED*op,DWORD*done,BOOL wait){
    assert(h==H(DEVICE)&&op&&done);*done=0;
    if(op==m.pendingWait){
        if(!m.waitCanceled&&!m.waitDone){assert(!wait);return fail(ERROR_IO_INCOMPLETE);}
        m.pendingWait=NULL;
        if(m.waitCanceled){assert(wait);return fail(ERROR_OPERATION_ABORTED);}
        if(m.waitCompleteErr)return fail(m.waitCompleteErr);
        return TRUE;
    }
    assert(op==m.asyncOp);m.asyncOp=NULL;
    if(m.asyncCanceled&&!m.asyncRace){assert(wait);return fail(ERROR_OPERATION_ABORTED);}
    if(m.asyncErr)return fail(m.asyncErr);
    return TRUE;
}
DWORD WaitForSingleObject(HANDLE h,DWORD timeout){
    assert(h==H(COMPLETE)&&m.asyncOp&&timeout==160);
    return m.asyncWait;
}
static const PadReport sample={XUSB_GAMEPAD_A,7,231,-123,321,32767,-32768};
static const PadReport zero={0};
static void report(int index,PadReport sample){assert(index<m.r&&!memcmp(&m.reports[index],&sample,12));}
int main(void){
    Xbox b={0};
    reset();m.count=0;assert(!bus_present());assert(bus_tick(&b,sample,10)==ERROR_NOT_FOUND&&b.step==BUS_FIND);
    finish(&b,"driver absent");
    reset();m.listErr=ERROR_ACCESS_DENIED;assert(!bus_present());assert(bus_tick(&b,sample,10)==ERROR_ACCESS_DENIED);finish(&b,"setup list denied");
    reset();m.openErr=ERROR_ACCESS_DENIED;assert(bus_present());assert(bus_tick(&b,sample,10)==ERROR_ACCESS_DENIED&&b.step==BUS_OPEN);finish(&b,"driver open denied");
    for(int i=1;i<=2;i++){reset();m.failEvent=i;assert(bus_tick(&b,sample,10)==ERROR_OUTOFMEMORY);finish(&b,"event allocation failure");}
    reset();m.versionErr=ERROR_INVALID_HANDLE;assert(bus_tick(&b,sample,10)==ERROR_INVALID_HANDLE&&b.step==BUS_VERSION&&!m.plugCount);finish(&b,"incompatible driver");
    reset();m.occupied=0xffff;assert(bus_tick(&b,sample,10)==ERROR_BUSY&&b.step==BUS_ADD&&m.plugCount==16);finish(&b,"all 16 serials busy; never unplug others");
    for(int mask=0;mask<=3;mask++){
        reset();m.occupied=mask;assert(bus_present());assert(!bus_tick(&b,sample,100));
        assert(m.owned==(mask==3?3:(mask==1?2:1))&&b.number==m.owned&&b.ready&&b.step==BUS_LIVE&&b.player==2&&m.r==1);
        assert(m.plugCount==m.owned);report(0,sample);
        assert(!bus_tick(&b,sample,599)&&m.r==1);
        assert(!bus_tick(&b,sample,600)&&m.r==2);report(1,sample);
        PadReport altered=sample;altered.buttons=XUSB_GAMEPAD_B;assert(!bus_tick(&b,altered,601)&&m.r==3);report(2,altered);
        finish(&b,"slot ownership, live sample, debounce, heartbeat, neutral, unplug");
        assert(m.r==4&&m.unplugged==1);report(3,zero);
    }
    reset();m.waitErr=ERROR_IO_PENDING;assert(!bus_tick(&b,zero,100)&&b.pending&&b.step==BUS_WAIT&&!m.submits);
    assert(!bus_tick(&b,sample,12099)&&!m.submits);m.waitDone=true;
    assert(!bus_tick(&b,sample,12100)&&b.ready&&!b.pending&&m.r==1);report(0,sample);finish(&b,"async ready uses newest state");
    reset();m.waitErr=ERROR_IO_PENDING;assert(!bus_tick(&b,sample,100));
    assert(bus_tick(&b,sample,12100)==ERROR_TIMEOUT&&b.pending);finish(&b,"12 s timeout, cancel and drain, unplug");assert(m.waitCancelCount==1&&!m.submits);
    reset();m.waitErr=ERROR_IO_PENDING;assert(!bus_tick(&b,sample,100));finish(&b,"immediate disconnect during PnP wait");assert(m.waitCancelCount==1&&!m.submits);
    reset();m.waitErr=ERROR_IO_PENDING;assert(!bus_tick(&b,sample,100));m.waitDone=true;m.waitCompleteErr=ERROR_DEVICE_NOT_CONNECTED;
    assert(bus_tick(&b,sample,105)==ERROR_DEVICE_NOT_CONNECTED&&!b.pending);finish(&b,"asynchronous readiness failure");assert(!m.waitCancelCount&&!m.submits);
    reset();m.waitErr=ERROR_NOT_READY;assert(bus_tick(&b,sample,100)==ERROR_NOT_READY);finish(&b,"synchronous readiness failure");
    reset();m.submitErr=ERROR_BUSY;assert(!bus_tick(&b,sample,100)&&!b.sent&&b.step==BUS_SEND);
    assert(!bus_tick(&b,sample,749));m.submitErr=0;assert(!bus_tick(&b,sample,750)&&b.sent&&m.r==1&&!b.retrySince);
    report(0,sample);finish(&b,"transient submission failure then success");
    reset();m.submitErr=ERROR_BUSY;assert(!bus_tick(&b,sample,100));assert(!bus_tick(&b,sample,749));assert(bus_tick(&b,sample,750)==ERROR_BUSY);
    finish(&b,"persistent submission failure escalates after 650 ms");
    reset();assert(!bus_tick(&b,sample,100));m.submitErr=ERROR_DEVICE_NOT_CONNECTED;assert(bus_tick(&b,zero,101)==ERROR_DEVICE_NOT_CONNECTED);
    m.submitErr=0;finish(&b,"loss of driver immediately reported");report(1,zero);
    reset();m.player=4;assert(!bus_tick(&b,sample,100)&&!b.player&&!m.polled);m.player=0;m.playerError=ERROR_DEVICE_NOT_CONNECTED;
    assert(!bus_tick(&b,sample,1100)&&!b.player&&m.polled==1);m.playerError=0;assert(!bus_tick(&b,sample,2100)&&b.player==1&&m.polled==2);
    m.errIndex=ERROR_NOT_READY;assert(!bus_tick(&b,sample,5099)&&b.player==1);
    assert(!bus_tick(&b,sample,5100)&&!b.player&&m.polled==2);finish(&b,"index bounds, offline and verified player, query intervals");
    reset();m.asyncCode=IOCTL_XUSB_SUBMIT_REPORT;assert(!bus_tick(&b,sample,10)&&b.sent);finish(&b,"asynchronous submission");report(0,sample);report(1,zero);
    reset();m.asyncCode=IOCTL_VIGEM_CHECK_VERSION;m.asyncErr=ERROR_INVALID_HANDLE;assert(bus_tick(&b,sample,10)==ERROR_INVALID_HANDLE);finish(&b,"async version rejection");
    reset();m.asyncCode=IOCTL_VIGEM_PLUGIN_TARGET;m.asyncWait=WAIT_TIMEOUT;assert(bus_tick(&b,sample,10)==ERROR_TIMEOUT&&m.asyncCancelCount==1&&!m.owned);finish(&b,"async plugin timeout, no wildcard");
    reset();m.asyncCode=IOCTL_VIGEM_PLUGIN_TARGET;m.asyncWait=WAIT_TIMEOUT;m.asyncRace=true;assert(!bus_tick(&b,sample,10)&&m.asyncCancelCount==1&&m.owned==1&&b.sent);finish(&b,"completion racing cancellation");
    reset();m.occupied=1;assert(!bus_tick(&b,sample,10)&&b.number==2);bus_close(&b);m.occupied=2;assert(!bus_tick(&b,sample,11)&&b.number==1);finish(&b,"reconnect after ownership changes");assert(m.added==2);
    puts("All simulated XBus tests passed.");
}
