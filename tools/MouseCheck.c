/* Local Win32 mouse check. See all sources delivered to this client area.
   No hooks, input injection, mouse capture, file writes, or device access. */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <windowsx.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

enum { WIDTH = 690, HEIGHT = 460 };
enum { L = 0, R, M, X1, X2, KEYS };
typedef struct {
    unsigned moves, clicks[KEYS], drags, leftDown, leftUp, up, down;
    POINT last, start;
    bool tracking, haveLast, dragging, pressed[KEYS];
} Counts;
static Counts counts;
static bool russian;
static ULONGLONG started, duration, nextLog;
static const char *reason = "close";
static HFONT heading, body, number;
static const COLORREF ink = RGB(240,246,253), faint = RGB(169,188,209);
static const COLORREF accent = RGB(104,232,206);

static void report(const char *type, ULONGLONG ms) {
    const unsigned *a = counts.clicks;
    printf("%s ms=%llu moves=%u left=%u right=%u middle=%u back=%u forward=%u "
           "drag=%u left_down=%u left_up=%u wheel_up=%u wheel_down=%u\n",
           type, (unsigned long long)ms, counts.moves, a[L], a[R], a[M], a[X1],
           a[X2], counts.drags, counts.leftDown, counts.leftUp, counts.up, counts.down);
    fflush(stdout);
}

static void text(HDC dc, int x, int y, const wchar_t *s, HFONT font, COLORREF color) {
    SelectObject(dc, font);
    SetTextColor(dc, color);
    TextOutW(dc, x, y, s, (int)wcslen(s));
}

static void tile(HDC dc, int col, int y, const wchar_t *label, unsigned n, bool paired) {
    int x = 22 + 162 * col;
    wchar_t value[40];
    if (paired) swprintf(value, 40, L"%u / %u", n, counts.clicks[X2]);
    else swprintf(value, 40, L"%u", n);
    text(dc,x,y,label,body,faint);
    text(dc,x,y+18,value,number,n || (paired && counts.clicks[X2]) ? accent : ink);
}

static void paint(HWND w) {
    PAINTSTRUCT ps;
    HDC target = BeginPaint(w, &ps);
    HDC dc = CreateCompatibleDC(target);
    HBITMAP image = CreateCompatibleBitmap(target, WIDTH, HEIGHT);
    if (dc && image) {
        HGDIOBJ oldImage = SelectObject(dc, image);
        HGDIOBJ oldFont = GetCurrentObject(dc, OBJ_FONT);
        SetBkMode(dc, TRANSPARENT);
        RECT area = {0, 0, WIDTH, HEIGHT};
        SetDCBrushColor(dc, RGB(15,21,30));
        FillRect(dc, &area, GetStockObject(DC_BRUSH));
        ULONGLONG elapsed = GetTickCount64() - started;
        unsigned left = elapsed >= duration ? 0 : (unsigned)((duration - elapsed + 999) / 1000);
        wchar_t timer[48];
        swprintf(timer, 48, russian ? L"Осталось %u с     Esc — выход" : L"%u s left     Esc to exit", left);
        text(dc,22,15,russian ? L"Проверка мыши" : L"Mouse test",heading,ink);
        text(dc,447,21,timer,body,accent);
        text(dc,22,54,russian ? L"Подвигай курсор правым трекпадом. Нажми RT, затем LT."
                              : L"Move the pointer with the right trackpad. Press RT, then LT.",body,ink);
        text(dc,22,76,russian ? L"Удерживая RT, перетащи курсор по полю. Прокрути левый трекпад вверх и вниз."
                              : L"Hold RT and drag inside the box. Scroll up and down with the left trackpad.",body,ink);
        RECT field = {22,108,WIDTH-22,298};
        SetDCBrushColor(dc, counts.pressed[L] ? RGB(22,67,69) : RGB(26,39,54));
        FillRect(dc, &field, GetStockObject(DC_BRUSH));
        const wchar_t *hint;
        if (!counts.pressed[L]) hint = russian ? L"Здесь можно щёлкать и перетаскивать" : L"Click and drag here";
        else if (counts.dragging) hint = russian ? L"Отпусти RT внутри окна" : L"Release RT inside the window";
        else hint = russian ? L"Левая кнопка нажата" : L"Left button pressed";
        SelectObject(dc, body);
        SetTextColor(dc,counts.pressed[L] ? accent : faint);
        DrawTextW(dc,hint,-1,&field,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        if (counts.dragging) {
            HGDIOBJ oldPen = SelectObject(dc, GetStockObject(DC_PEN));
            SetDCPenColor(dc,accent);
            MoveToEx(dc,counts.start.x,counts.start.y,NULL);
            LineTo(dc,counts.last.x,counts.last.y);
            SelectObject(dc,oldPen);
        }
        tile(dc,0,310,russian ? L"Движения" : L"Moves",counts.moves,false);
        tile(dc,1,310,russian ? L"Левая кнопка" : L"Left clicks",counts.clicks[L],false);
        tile(dc,2,310,russian ? L"Правая кнопка" : L"Right clicks",counts.clicks[R],false);
        tile(dc,3,310,russian ? L"Перетаскивания" : L"Drags",counts.drags,false);
        tile(dc,0,366,russian ? L"Прокрутка вверх" : L"Scroll up",counts.up,false);
        tile(dc,1,366,russian ? L"Прокрутка вниз" : L"Scroll down",counts.down,false);
        tile(dc,2,366,russian ? L"Средняя кнопка" : L"Middle clicks",counts.clicks[M],false);
        tile(dc,3,366,russian ? L"Назад / вперёд" : L"Back / Forward",counts.clicks[X1],true);
        text(dc,22,429,russian ? L"Учитывается ввод от всех устройств. Во время теста не трогай обычную мышь."
                               : L"This test counts input from all devices. Leave your mouse untouched.",body,faint);
        BitBlt(target,0,0,WIDTH,HEIGHT,dc,0,0,SRCCOPY);
        SelectObject(dc,oldFont);
        SelectObject(dc,oldImage);
    }
    if (image) DeleteObject(image);
    if (dc) DeleteDC(dc);
    EndPaint(w, &ps);
}

static void reset_contact(void) {
    counts.haveLast = counts.dragging = false;
    for (int i = 0; i < KEYS; ++i) counts.pressed[i] = false;
}

static void mouse(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    RECT client;
    /* Wheel coordinates are in screen space, even with client focus. */
    if (msg == WM_MOUSEWHEEL && !ScreenToClient(w,&p)) return;
    if (!GetClientRect(w,&client) || !PtInRect(&client,p)) return;
    if (msg == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta > 0) ++counts.up;
        if (delta < 0) ++counts.down;
        return;
    }
    if (!counts.tracking) {
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0};
        counts.tracking = TrackMouseEvent(&t) != FALSE;
    }
    if (msg == WM_MOUSEMOVE) {
        if (counts.haveLast && (counts.last.x != p.x || counts.last.y != p.y)) ++counts.moves;
        counts.haveLast = true;
        counts.last = p;
        if (counts.pressed[L] && (wp & MK_LBUTTON) &&
            (labs(p.x - counts.start.x) >= 4 || labs(p.y - counts.start.y) >= 4))
            counts.dragging = true;
        return;
    }
    int k;
    switch (msg) {
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: k = L; break;
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: k = R; break;
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: k = M; break;
        default: k = GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? X1 : X2;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
        msg == WM_MBUTTONDOWN || msg == WM_XBUTTONDOWN) {
        counts.pressed[k] = true;
        if (k == L) {
            ++counts.leftDown;
            counts.dragging = false;
            counts.start = p;
        }
    } else {
        if (counts.pressed[k]) ++counts.clicks[k];
        if (k == L) {
            ++counts.leftUp;
            if (counts.dragging && counts.pressed[L]) ++counts.drags;
            counts.dragging = false;
        }
        counts.pressed[k] = false;
    }
}

static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_MOUSEMOVE: case WM_MOUSEWHEEL:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP:
    case WM_XBUTTONDOWN: case WM_XBUTTONUP:
        mouse(w,msg,wp,lp);
        return msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP ? TRUE : 0;
    case WM_MOUSELEAVE:
        counts.tracking = false;
        reset_contact();
        return 0;
    case WM_KILLFOCUS: case WM_CANCELMODE:
        reset_contact();
        break;
    case WM_APPCOMMAND: return TRUE;
    case WM_CONTEXTMENU: case WM_MOUSEHWHEEL: return 0;
    case WM_PAINT: paint(w); return 0;
    case WM_TIMER: {
        ULONGLONG ms = GetTickCount64() - started;
        if (ms >= duration) {
            reason = "timeout";
            DestroyWindow(w);
        } else {
            if (ms >= nextLog) {
                report("sample",ms);
                nextLog = (ms / 1000 + 1) * 1000;
            }
            InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { reason = "esc"; DestroyWindow(w); return 0; }
        break;
    case WM_DESTROY:
        KillTimer(w,1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}

static HFONT font(int pixels,int weight) {
    return CreateFontW(-pixels,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
                       DEFAULT_PITCH,L"Segoe UI");
}

int main(int argc,char **argv) {
    char *end = NULL;
    long sec = argc == 2 ? strtol(argv[1], &end, 10) : 30;
    if (argc > 2 || (end && *end) || sec < 1 || sec > 120) {
        fputs("Usage: MouseCheck.exe [1..120]\n",stderr);
        return 2;
    }
    russian = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
    WNDCLASSW cls = {0};
    cls.hInstance = GetModuleHandleW(NULL);
    cls.lpfnWndProc = proc;
    cls.lpszClassName = L"SteamControllerDesktop.MouseCheck";
    cls.hCursor = LoadCursorW(NULL,MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&cls)) {
        fprintf(stderr,"RegisterClass failed: %lu\n",GetLastError());
        return 1;
    }
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect = {0,0,WIDTH,HEIGHT}, work = {0};
    if (!AdjustWindowRect(&rect,style,FALSE) ||
        !SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)) {
        fprintf(stderr,"Window placement failed: %lu\n",GetLastError());
        return 1;
    }
    int width = rect.right - rect.left, height = rect.bottom - rect.top;
    const wchar_t *title = russian ? L"Steam Controller Desktop · Проверка мыши" : L"Steam Controller Desktop · Mouse test";
    HWND w = CreateWindowExW(0,cls.lpszClassName,title,style,
        work.left + (work.right-work.left-width)/2, work.top + (work.bottom-work.top-height)/2,
        width,height,NULL,NULL,cls.hInstance,NULL);
    if (!w) {
        fprintf(stderr,"CreateWindow failed: %lu\n",GetLastError());
        return 1;
    }
    heading = font(25,FW_SEMIBOLD);
    body = font(15,FW_NORMAL);
    number = font(21,FW_SEMIBOLD);
    started = GetTickCount64();
    duration = (ULONGLONG)sec * 1000;
    nextLog = 1000;
    if (!SetTimer(w,1,50,NULL)) {
        fprintf(stderr,"SetTimer failed: %lu\n",GetLastError());
        DestroyWindow(w);
        return 1;
    }
    printf("mousecheck seconds=%ld source=all_client_mouse_messages wheel=messages "
           "clicks=paired left_includes_drag=1\n",sec);
    fflush(stdout);
    ShowWindow(w,SW_SHOWNORMAL);
    UpdateWindow(w);
    MSG msg;
    int status;
    while ((status = GetMessageW(&msg,NULL,0,0)) > 0) DispatchMessageW(&msg);
    DeleteObject(heading);
    DeleteObject(body);
    DeleteObject(number);
    if (status < 0) {
        fputs("GetMessage failed\n",stderr);
        return 1;
    }
    char label[32];
    snprintf(label,sizeof label,"final reason=%s",reason);
    report(label,GetTickCount64() - started);
    return 0;
}
