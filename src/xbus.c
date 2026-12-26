/* ViGEmBus public user-mode interface, version 1. No service, game hooks or DLL next to a game.
   vendor/ViGEm is the upstream MIT-licensed SDK, revision b66d02d. */
#include "xbus.h"
#include <setupapi.h>
#include <winioctl.h>
#include <xinput.h>
#include <stdlib.h>
#include <string.h>
#include <initguid.h>
#include <ViGEm/km/BusShared.h>

_Static_assert(sizeof(XUSB_REPORT)==sizeof(PadReport),"Check report size");
_Static_assert(offsetof(XUSB_REPORT,sThumbRX)==offsetof(PadReport,rx),"Check right stick");
_Static_assert(sizeof(VIGEM_WAIT_DEVICE_READY)==8,"Check PnP request size");
_Static_assert(sizeof(XUSB_SUBMIT_REPORT)==20,"Unexpected submission ABI");

static HDEVINFO devices(void) {
    return SetupDiGetClassDevsW(&GUID_DEVINTERFACE_BUSENUM_VIGEM,NULL,NULL,
        DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
}
bool bus_present(void) {
    HDEVINFO list=devices();
    if(list==INVALID_HANDLE_VALUE) return false;
    SP_DEVICE_INTERFACE_DATA iface={0};iface.cbSize=sizeof iface;
    BOOL ok=SetupDiEnumDeviceInterfaces(list,NULL,&GUID_DEVINTERFACE_BUSENUM_VIGEM,0,&iface);
    SetupDiDestroyDeviceInfoList(list);
    return ok!=FALSE;
}
static DWORD open_one(Xbox *b) {
    b->step=BUS_FIND;
    HDEVINFO list=devices();
    if(list==INVALID_HANDLE_VALUE) return GetLastError();
    DWORD err=ERROR_NOT_FOUND;
    SP_DEVICE_INTERFACE_DATA iface={0};iface.cbSize=sizeof iface;
    for(DWORD j=0;SetupDiEnumDeviceInterfaces(list,NULL,&GUID_DEVINTERFACE_BUSENUM_VIGEM,j,&iface);j++) {
        DWORD n=0;
        SetupDiGetDeviceInterfaceDetailW(list,&iface,NULL,0,&n,NULL);
        if(n<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || n>65536) continue;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W path=malloc(n);
        if(!path) {err=ERROR_OUTOFMEMORY;break;}
        path->cbSize=sizeof *path;
        if(SetupDiGetDeviceInterfaceDetailW(list,&iface,path,n,NULL,NULL)) {
            b->step=BUS_OPEN;
            HANDLE h=CreateFileW(path->DevicePath,GENERIC_READ|GENERIC_WRITE,
                FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OVERLAPPED|FILE_FLAG_NO_BUFFERING|FILE_FLAG_WRITE_THROUGH,NULL);
            if(h==INVALID_HANDLE_VALUE) err=GetLastError();
            else {b->device=h;err=0;}
        }
        free(path);
        if(!err) break;
    }
    SetupDiDestroyDeviceInfoList(list);
    return err;
}
/* Short commands share a reusable event. The separate PnP wait below must
   not block HID reads or the Steam/lock checks while Windows adds the device. */
static DWORD call(Xbox *b,DWORD code,void *data,DWORD size,bool reply) {
    OVERLAPPED ov={0};ov.hEvent=b->complete;
    ResetEvent(ov.hEvent);
    DWORD moved=0;
    if(DeviceIoControl(b->device,code,data,size,reply?data:NULL,reply?size:0,&moved,&ov))
        return ERROR_SUCCESS;
    DWORD err=GetLastError();
    if(err!=ERROR_IO_PENDING) return err;
    if(WaitForSingleObject(ov.hEvent,160)!=WAIT_OBJECT_0) {
        CancelIoEx(b->device,&ov);
        if(GetOverlappedResult(b->device,&ov,&moved,TRUE)) return ERROR_SUCCESS;
        return ERROR_TIMEOUT;
    }
    return GetOverlappedResult(b->device,&ov,&moved,FALSE)?0:GetLastError();
}
static DWORD submit(Xbox *b,PadReport state) {
    XUSB_SUBMIT_REPORT input={0};
    input.Size=sizeof input;input.SerialNo=b->number;
    memcpy(&input.Report,&state,sizeof state);
    return call(b,IOCTL_XUSB_SUBMIT_REPORT,&input,sizeof input,false);
}
void bus_close(Xbox *b) {
    if(b->pending) {
        DWORD n;
        CancelIoEx(b->device,&b->starting);
        GetOverlappedResult(b->device,&b->starting,&n,TRUE);
        b->pending=false;
    }
    if(b->number && b->device) {
        if(b->ready) submit(b,(PadReport){0});
        /* Never use the wildcard serial zero. Remove only our own target. */
        VIGEM_UNPLUG_TARGET off={sizeof off,b->number};
        call(b,IOCTL_VIGEM_UNPLUG_TARGET,&off,sizeof off,false);
    }
    if(b->starting.hEvent) CloseHandle(b->starting.hEvent);
    if(b->complete) CloseHandle(b->complete);
    if(b->device) CloseHandle(b->device);
    *b=(Xbox){0};
}
static DWORD begin(Xbox *b,ULONGLONG now) {
    DWORD err=open_one(b);
    if(err) return err;
    b->complete=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!b->complete) return GetLastError();
    b->starting.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!b->starting.hEvent) return GetLastError();
    b->step=BUS_VERSION;
    VIGEM_CHECK_VERSION check={sizeof check,VIGEM_COMMON_VERSION};
    err=call(b,IOCTL_VIGEM_CHECK_VERSION,&check,sizeof check,false);
    if(err) return err;
    b->step=BUS_ADD;
    /* Serial numbers are bus addresses, not player indices. Occupied
       numbers can belong to another application. Never unplug those. */
    for(DWORD number=1;number<=16;number++) {
        VIGEM_PLUGIN_TARGET add={sizeof add,number,Xbox360Wired,0x045e,0x028e};
        err=call(b,IOCTL_VIGEM_PLUGIN_TARGET,&add,sizeof add,false);
        if(!err) {b->number=number;break;}
        if(err==ERROR_TIMEOUT || err==ERROR_DEVICE_NOT_CONNECTED || err==ERROR_INVALID_HANDLE) break;
    }
    if(!b->number) return err?err:ERROR_BUSY;
    b->step=BUS_WAIT;
    b->waitArgs[0]=sizeof b->waitArgs;b->waitArgs[1]=b->number;
    DWORD n=0;
    if(DeviceIoControl(b->device,IOCTL_VIGEM_WAIT_DEVICE_READY,
        b->waitArgs,sizeof b->waitArgs,NULL,0,&n,&b->starting)) {
        b->ready=true;
    } else {
        err=GetLastError();
        if(err!=ERROR_IO_PENDING) return err;
        b->pending=true;
        b->deadline=now+12000;
    }
    return 0;
}
static void check_player(Xbox *b,ULONGLONG now) {
    if(now<b->nextIndex) return;
    XUSB_GET_USER_INDEX q={sizeof q,b->number,0xffffffffu};
    XINPUT_STATE s;
    b->player=0;
    if(!call(b,IOCTL_XUSB_GET_USER_INDEX,&q,sizeof q,true) && q.UserIndex<4 &&
        XInputGetState(q.UserIndex,&s)==ERROR_SUCCESS) b->player=(int)q.UserIndex+1;
    b->nextIndex=now+(b->player?3000:1000);
}
DWORD bus_tick(Xbox *b,PadReport value,ULONGLONG now) {
    if(!b->device) {
        DWORD err=begin(b,now);
        if(err) return err;
    }
    if(b->pending) {
        DWORD n=0;
        if(!GetOverlappedResult(b->device,&b->starting,&n,FALSE)) {
            DWORD err=GetLastError();
            if(err==ERROR_IO_INCOMPLETE) return now<b->deadline?0:ERROR_TIMEOUT;
            b->pending=false;
            return err;
        }
        b->pending=false;b->ready=true;
    }
    if(!b->ready) return ERROR_NOT_READY;
    if(!b->sent || memcmp(&value,&b->last,sizeof value) || now>=b->heartbeat) {
        b->step=BUS_SEND;
        DWORD err=submit(b,value);
        if(err) {
            /* The USB stack can briefly lack a pending read when a game starts. */
            if(err!=ERROR_TIMEOUT && err!=ERROR_DEVICE_NOT_CONNECTED && err!=ERROR_INVALID_HANDLE) {
                if(!b->retrySince) b->retrySince=now;
                if(now-b->retrySince<650) return 0;
            }
            return err;
        }
        b->last=value;b->sent=true;b->heartbeat=now+500;
    }
    b->retrySince=0;
    b->step=BUS_LIVE;
    check_player(b,now);
    return 0;
}
