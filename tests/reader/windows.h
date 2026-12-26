/* Test-only types used by the selected Windows reader functions. */
#pragma once
#include <stdint.h>
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef uint64_t ULONGLONG;
typedef int BOOL;
typedef uint8_t BYTE;
typedef uint16_t USHORT;
typedef long long HANDLE;
typedef struct { HANDLE hEvent; } OVERLAPPED;
typedef struct { long long QuadPart; } LARGE_INTEGER;
typedef struct { int type; struct {LONG dx,dy;DWORD dwFlags,mouseData;} mi;} INPUT;
enum {INPUT_MOUSE=0,MOUSEEVENTF_MOVE=1,MOUSEEVENTF_LEFTDOWN=2,MOUSEEVENTF_LEFTUP=4,
MOUSEEVENTF_RIGHTDOWN=8,MOUSEEVENTF_RIGHTUP=16,MOUSEEVENTF_MIDDLEDOWN=32,
MOUSEEVENTF_MIDDLEUP=64,MOUSEEVENTF_XDOWN=128,MOUSEEVENTF_XUP=256,MOUSEEVENTF_WHEEL=2048,
XBUTTON1=1,XBUTTON2=2,WHEEL_DELTA=120,ERROR_BAD_LENGTH=24};
