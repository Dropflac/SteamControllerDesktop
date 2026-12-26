/* One non-activating keyboard, drawn from the same geometry used for
   D-pad navigation. No application text is captured or mirrored. */
enum { BOARD_W=1356,BOARD_H=434 };
static HWND keyboardWindow;
static const wchar_t *key_caption(KeyView v,int code,wchar_t *buf) {
    switch(code) {
        case KEY_SHIFT:return L"LT    Shift";
        case KEY_CAPS:return L"Caps";
        case KEY_LANG:return v.ru?L"RU / EN":L"EN / RU";
        case KEY_SPACE:return tr(UI_KEY_SPACE);
        case KEY_ERASE:return tr(UI_KEY_ERASE);
        case KEY_ENTER:return L"RT    Enter";
        case KEY_LEFT:return L"←";
        case KEY_RIGHT:return L"→";
        case KEY_PASTE:return tr(UI_PASTE);
        case KEY_POSITION:return v.top?tr(UI_MOVE_DOWN):tr(UI_MOVE_UP);
        case KEY_TAB:return L"Tab";
        default:buf[0]=(wchar_t)code;buf[1]=0;return buf;
    }
}
static void draw_keyboard(HDC dc) {
    KeyView v=view.keys;
    block(dc,0,0,BOARD_W,BOARD_H,0,RGB(29,38,49));
    for(int row=0;row<KEY_ROWS;row++) {
        for(int col=0;col<key_columns(row);col++) {
            int edge=key_edge(row,col);
            int x=9+edge*24,w=24*(key_edge(row,col+1)-edge)-6,y=9+row*74;
            int code=key_value(v,row,col);
            bool hot=v.row==row && v.col==col;
            bool on=(code==KEY_SHIFT && v.shift) || (code==KEY_CAPS && v.caps);
            bool action=code>=KEY_SHIFT;
            COLORREF fill=hot?(v.flash?ACCENT:RGB(246,250,255)):on?RGB(35,81,105):
                          action?RGB(9,15,23):RGB(15,23,33);
            wchar_t buf[2];
            block(dc,x,y,w,68,5,fill);
            KeyView alternate=v;alternate.shift=!v.shift;
            int alt=key_value(alternate,row,col);
            bool hint=!action && alt!=code && (row==0 || wcschr(L";:'\",.<>/?[]{}\\|",code));
            if(hint) {
                wchar_t other[2]={(wchar_t)alt,0};
                label(dc,other,small,hot?PANEL:SOFT,x,y+3,w,20,DT_CENTER);
            }
            HFONT font=!action || code==KEY_LEFT || code==KEY_RIGHT?title:sub;
            label(dc,key_caption(v,code,buf),font,hot?BG:INK,x,y+(hint?14:0),w,hint?49:68,DT_CENTER);
        }
    }
    const wchar_t *names[]={tr(UI_DPAD),L"A",L"X",L"Y",L"RT",L"RB",L"B"};
    const wchar_t *actions[]={tr(UI_SELECT),tr(UI_TYPE),tr(UI_ERASE),tr(UI_SPACE),L"Enter",tr(UI_LANGUAGE),tr(UI_CLOSE)};
    int x=28;
    for(int j=0;j<7;j++) {
        int width=j?44:132;
        block(dc,x,386,width,34,8,RGB(49,67,86));
        label(dc,names[j],sub,ACCENT,x,386,width,34,DT_CENTER);
        label(dc,actions[j],sub,INK,x+width+12,386,102,34,DT_LEFT);
        x+=j?175:242;
    }
}
static LRESULT CALLBACK keyboard_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
            RECT r;GetClientRect(h,&r);
            HDC buffer=CreateCompatibleDC(dc);
            HBITMAP image=CreateCompatibleBitmap(dc,px(BOARD_W),px(BOARD_H));
            if(buffer && image) {
                HGDIOBJ old=SelectObject(buffer,image);
                draw_keyboard(buffer);
                SetStretchBltMode(dc,HALFTONE);
                SetBrushOrgEx(dc,0,0,NULL);
                StretchBlt(dc,0,0,r.right,r.bottom,buffer,0,0,px(BOARD_W),px(BOARD_H),SRCCOPY);
                SelectObject(buffer,old);
            }
            if(image) DeleteObject(image);
            if(buffer) DeleteDC(buffer);
            EndPaint(h,&ps);return 0;
        }
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static bool create_keyboard(void) {
    WNDCLASSW wc={.hInstance=instance,.lpfnWndProc=keyboard_proc,.lpszClassName=L"SCD.Keyboard"};
    if(!RegisterClassW(&wc)) return false;
    keyboardWindow=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        wc.lpszClassName,tr(UI_KEYBOARD_TITLE),WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
    return keyboardWindow!=NULL;
}
static void update_keyboard(bool wasOpen) {
    if(wasOpen!=view.keys.open) SetTimer(win,1,view.keys.open?16:80,NULL);
    if(!view.keys.open) { ShowWindow(keyboardWindow,SW_HIDE); return; }
    static bool atTop;
    if(!wasOpen || atTop!=view.keys.top) {
        atTop=view.keys.top;
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if(!GetMonitorInfoW(MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY),&mi)) return;
        RECT work=mi.rcWork;
        int w=px(BOARD_W),maxWidth=work.right-work.left-20;
        int maxHeight=(work.bottom-work.top)*46/100;
        if(maxWidth>MulDiv(maxHeight,BOARD_W,BOARD_H)) maxWidth=MulDiv(maxHeight,BOARD_W,BOARD_H);
        if(w>maxWidth) w=maxWidth;
        int h=MulDiv(w,BOARD_H,BOARD_W);
        SetWindowRgn(keyboardWindow,CreateRoundRectRgn(0,0,w+1,h+1,px(30),px(30)),FALSE);
        SetWindowPos(keyboardWindow,HWND_TOPMOST,(work.right+work.left-w)/2,atTop?work.top+px(20):work.bottom-h-px(20),
                     w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    }
    InvalidateRect(keyboardWindow,NULL,FALSE);
}
