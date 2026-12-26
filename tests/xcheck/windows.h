#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef void *HANDLE, *HDEVINFO;
typedef int BOOL;
typedef uint32_t DWORD, ULONG;
typedef uint8_t BYTE, UCHAR;
typedef uint16_t USHORT;
typedef int16_t SHORT;
typedef uint64_t ULONGLONG;
typedef struct { DWORD cbSize; } SP_DEVICE_INTERFACE_DATA;
typedef struct { DWORD cbSize; char DevicePath[4]; } SP_DEVICE_INTERFACE_DETAIL_DATA_W,*PSP_DEVICE_INTERFACE_DETAIL_DATA_W;
typedef struct { HANDLE hEvent; } OVERLAPPED;
typedef struct { BYTE b[16]; } XINPUT_STATE;
#define TRUE 1
#define FALSE 0
#define VOID void
#define FORCEINLINE static inline
#define _In_
#define _Inout_
#define _Out_
#define IN
#define OUT
#define RtlZeroMemory(p,n) memset(p,0,n)
#define DEFINE_GUID(name,...) static const int name=1
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define CTL_CODE(t,i,m,a) ((i)|((a)<<14))
#define FILE_READ_DATA 1
#define FILE_WRITE_DATA 2
#define DIGCF_DEVICEINTERFACE 1
#define DIGCF_PRESENT 2
#define GENERIC_READ 1
#define GENERIC_WRITE 2
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 1
#define FILE_FLAG_OVERLAPPED 2
#define FILE_FLAG_NO_BUFFERING 4
#define FILE_FLAG_WRITE_THROUGH 8
enum { ERROR_SUCCESS=0, ERROR_ACCESS_DENIED=5, ERROR_INVALID_HANDLE=6, ERROR_OUTOFMEMORY=14,
       ERROR_NOT_READY=21, ERROR_BUSY=170, ERROR_OPERATION_ABORTED=995, ERROR_IO_INCOMPLETE=996,
       ERROR_IO_PENDING=997, ERROR_DEVICE_NOT_CONNECTED=1167, ERROR_NOT_FOUND=1168, ERROR_TIMEOUT=1460,
       WAIT_OBJECT_0=0, WAIT_TIMEOUT=258 };
DWORD GetLastError(void);
HDEVINFO SetupDiGetClassDevsW(const int*,void*,void*,DWORD);
BOOL SetupDiEnumDeviceInterfaces(HDEVINFO,void*,const int*,DWORD,SP_DEVICE_INTERFACE_DATA*);
BOOL SetupDiDestroyDeviceInfoList(HDEVINFO);
BOOL SetupDiGetDeviceInterfaceDetailW(HDEVINFO,SP_DEVICE_INTERFACE_DATA*,PSP_DEVICE_INTERFACE_DETAIL_DATA_W,DWORD,DWORD*,void*);
HANDLE CreateFileW(const char*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
HANDLE CreateEventW(void*,BOOL,BOOL,void*);
BOOL CloseHandle(HANDLE);
BOOL CancelIoEx(HANDLE,OVERLAPPED*);
BOOL ResetEvent(HANDLE);
BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,OVERLAPPED*);
BOOL GetOverlappedResult(HANDLE,OVERLAPPED*,DWORD*,BOOL);
DWORD WaitForSingleObject(HANDLE,DWORD);
DWORD XInputGetState(DWORD,XINPUT_STATE*);
