/* Non-activating overlay. Reader accepts commands only after the selection
   has been painted, and screen snips only after the overlay has gone away. */
enum { QUICK_W=620,QUICK_H=466 };
static HWND quickWindow;
static bool quickPainted;

static void quick_glyph(HDC dc,int action,int x,int y,COLORREF color,COLORREF bg) {
    POINT old;
    SetViewportOrgEx(dc,px(x),px(y),&old);
    switch(action) {
        case QUICK_LOUDER:case QUICK_QUIETER: {
            POINT shape[]={{0,px(12)},{px(7),px(12)},{px(16),px(5)},
                {px(16),px(29)},{px(7),px(22)},{0,px(22)}};
            HBRUSH b=CreateSolidBrush(color);
            HGDIOBJ prev=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Polygon(dc,shape,ARRAYSIZE(shape));
            SelectObject(dc,prev);SelectObject(dc,pen);DeleteObject(b);
            block(dc,20,16,14,3,1,color);
            if(action==QUICK_LOUDER) block(dc,25,11,3,13,1,color);
            break;
        }
        case QUICK_PLAY:case QUICK_PREVIOUS:case QUICK_NEXT: {
            int a=action==QUICK_PLAY?2:action==QUICK_NEXT?5:28;
            int tip=a+(action==QUICK_PREVIOUS?-16:16);
            POINT points[]={{px(a),px(5)},{px(a),px(29)},{px(tip),px(17)}};
            HBRUSH b=CreateSolidBrush(color);
            HGDIOBJ prev=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Polygon(dc,points,ARRAYSIZE(points));
            SelectObject(dc,prev);SelectObject(dc,pen);DeleteObject(b);
            if(action==QUICK_PLAY) {
                block(dc,20,6,5,23,1,color);
                block(dc,28,6,5,23,1,color);
            } else block(dc,action==QUICK_NEXT?24:5,6,4,23,1,color);
            break;
        }
        case QUICK_KEYBOARD:
            block(dc,-2,5,39,25,4,color);
            block(dc,0,7,35,21,2,bg);
            for(int j=0;j<2;j++) for(int k=0;k<5;k++)
                block(dc,3+6*k,10+6*j,5,4,1,color);
            block(dc,8,22,19,3,1,color);
            break;
        case QUICK_SWITCH:
            block(dc,0,10,26,21,4,color);
            block(dc,2,12,22,17,2,bg);
            block(dc,8,3,26,21,4,color);
            block(dc,10,9,22,13,1,bg);
            break;
        case QUICK_DESKTOP:
            block(dc,0,3,34,23,4,color);
            block(dc,2,5,30,19,2,bg);
            block(dc,15,25,4,5,1,color);
            block(dc,7,29,20,3,1,color);
            break;
        case QUICK_CAPTURE:
            for(int j=0;j<4;j++) {
                block(dc,j%2?21:1,j<2?2:29,12,3,1,color);
                block(dc,j%2?30:1,j<2?2:20,3,12,1,color);
            }
            block(dc,12,16,11,3,1,color);block(dc,16,12,3,11,1,color);
            break;
    }
    SetViewportOrgEx(dc,old.x,old.y,NULL);
}
static void quick_hint(HDC dc,int x,const wchar_t *key,TextId text,COLORREF color) {
    block(dc,x,410,32,32,16,color);
    label(dc,key,medium,BG,x,410,32,31,DT_CENTER);
    label(dc,tr(text),medium,INK,x+42,409,132,34,DT_LEFT);
}
static void draw_quick(HDC dc) {
    static const TextId names[]={UI_QUIETER,UI_PLAY_PAUSE,UI_LOUDER,UI_PREV_TRACK,UI_Q_KEYS,
        UI_NEXT_TRACK,UI_SWITCH_WINDOW,UI_SHOW_DESKTOP,UI_SNIP};
    _Static_assert(ARRAYSIZE(names)==QUICK_CAPTURE,"Quick actions and labels must match");
    QuickView q=view.quick;
    block(dc,0,0,QUICK_W+1,QUICK_H+1,0,BG);
    block(dc,24,21,42,30,8,LINE);
    label(dc,L"L5",medium,ACCENT,24,21,42,30,DT_CENTER);
    label(dc,tr(UI_QUICK),title,INK,78,16,249,40,DT_LEFT);
    if(q.confirm) {
        block(dc,24,72,572,314,16,PANEL);
        block(dc,282,111,56,56,28,RGB(246,205,127));
        block(dc,299,102,50,50,25,PANEL);
        label(dc,tr(UI_SLEEP_ASK),title,INK,35,183,550,42,DT_CENTER);
        label(dc,tr(UI_SLEEP_HOLD),sub,SOFT,35,233,550,36,DT_CENTER);
        block(dc,118,302,384,10,5,LINE);
        if(q.hold) block(dc,118,302,(int)q.hold*384/100,10,5,ACCENT);
        quick_hint(dc,250,L"B",UI_CANCEL,RGB(255,154,142));
        return;
    }
    label(dc,tr(UI_QUICK_MOVE),body,SOFT,326,17,269,38,DT_RIGHT);
    for(int k=0;k<9;k++) {
        int x=24+(k%3)*194,y=72+(k/3)*108;
        bool on=q.index==k;
        COLORREF fill=on?ACCENT:PANEL;
        block(dc,x,y,184,98,13,fill);
        quick_glyph(dc,k+1,x+75,y+15,on?BG:ACCENT,fill);
        label(dc,tr(names[k]),medium,on?BG:INK,x+5,y+54,174,29,DT_CENTER);
    }
    quick_hint(dc,50,L"A",UI_SELECT,ACCENT);
    quick_hint(dc,245,L"B",UI_CLOSE,RGB(255,154,142));
    quick_hint(dc,451,L"Y",UI_SLEEP,RGB(246,205,127));
}
static LRESULT CALLBACK quick_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST:return HTTRANSPARENT;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:
            quickPainted=paint_overlay(h,QUICK_W,QUICK_H,draw_quick);
            return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static bool create_quick(void) {
    WNDCLASSW wc={.hInstance=instance,.lpfnWndProc=quick_proc,.lpszClassName=L"SCD.QuickMenu"};
    if(!RegisterClassW(&wc)) return false;
    quickWindow=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,
        wc.lpszClassName,tr(UI_QUICK),WS_POPUP,0,0,0,0,NULL,NULL,instance,NULL);
    return quickWindow && SetLayeredWindowAttributes(quickWindow,0,246,LWA_ALPHA);
}
static void update_quick(bool wasOpen,bool changed) {
    if(!view.quick.open) {
        ShowWindow(quickWindow,SW_HIDE);
        quickPainted=false;
        if(!IsWindowVisible(quickWindow)) quick_view_shown((QuickView){0});
        return;
    }
    if(!wasOpen) {
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if(!GetMonitorInfoW(MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY),&mi)) return;
        RECT r=mi.rcWork;
        int w=px(QUICK_W),limit=MulDiv(r.bottom-r.top-24,QUICK_W,QUICK_H);
        if(w>r.right-r.left-24) w=r.right-r.left-24;
        if(w>limit) w=limit;
        int h=MulDiv(w,QUICK_H,QUICK_W);
        HRGN clip=CreateRoundRectRgn(0,0,w+1,h+1,px(36),px(36));
        if(clip && !SetWindowRgn(quickWindow,clip,FALSE)) DeleteObject(clip);
        if(!SetWindowPos(quickWindow,HWND_TOPMOST,(r.right+r.left-w)/2,(r.bottom+r.top-h)/2,
                         w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE)) return;
    }
    if(changed) {
        quickPainted=false;
        RedrawWindow(quickWindow,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    }
    if(quickPainted && IsWindowVisible(quickWindow)) quick_view_shown(view.quick);
}
