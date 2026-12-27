/* UI thread owns preferences, menus and dialogs. The WinHTTP thread
   touches only its private result, read after the handle is signaled. */
typedef struct { int status; wchar_t latest[48]; } VersionReply;
static VersionReply reply;

static DWORD WINAPI version_worker(void *arg) {
    VersionReply *result=arg;
    result->status=check_release(VERSION,result->latest);
    return 0;
}
static DWORD utc_minute(void) {
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    ULARGE_INTEGER value={.LowPart=t.dwLowDateTime,.HighPart=t.dwHighDateTime};
    return (DWORD)(value.QuadPart/600000000ULL);
}
static void open_release(void) {
    if(!available[0]) return;
    wchar_t url[160];
    swprintf(url,ARRAYSIZE(url),L"https://github.com/Dropflac/SteamControllerDesktop/releases/tag/v%ls",available);
    if((INT_PTR)ShellExecuteW(win,L"open",url,NULL,NULL,SW_SHOWNORMAL)<=32)
        MessageBoxW(win,tr(UI_BROWSER_ERROR),PRODUCT,MB_ICONWARNING);
}
static void begin_check(bool manual) {
    if(versionThread) { manualCheck|=manual;return; }
    manualCheck=manual;
    nextCheck=GetTickCount64()+3600000;
    reply=(VersionReply){.status=-1};
    versionThread=CreateThread(NULL,0,version_worker,&reply,0,NULL);
    if(!versionThread && manual)
        MessageBoxW(win,tr(UI_CHECK_FAILED),PRODUCT,MB_ICONWARNING);
}
static void poll_version(void) {
    ULONGLONG now=GetTickCount64();
    if(!versionThread) {
        if(dailyCheck && now>=nextCheck && view.state!=LOCKED) {
            nextCheck=now+60000;
            if(release_due(utc_minute(),lastChecked)) begin_check(false);
        }
        return;
    }
    if(WaitForSingleObject(versionThread,0)!=WAIT_OBJECT_0) return;
    CloseHandle(versionThread);
    versionThread=NULL;
    if(!dailyCheck && !manualCheck) return;
    if(reply.status>=0) {
        lastChecked=utc_minute();
        /* A read-only profile still gets the in-memory rate limit. */
        RegSetKeyValueW(HKEY_CURRENT_USER,PREF_KEY,L"ReleaseCheckMinute",REG_DWORD,&lastChecked,sizeof lastChecked);
        bool changed=reply.status>0 && wcscmp(available,reply.latest)!=0;
        wcscpy(available,reply.status>0?reply.latest:L"");
        pendingRelease=changed && !manualCheck;
        InvalidateRect(GetDlgItem(win,ID_UPDATES),NULL,FALSE);
    }
    if(!manualCheck) return;
    wchar_t text[256];
    if(reply.status<0) {
        MessageBoxW(win,tr(UI_CHECK_FAILED),PRODUCT,MB_ICONWARNING);
    } else if(!reply.status) {
        swprintf(text,ARRAYSIZE(text),tr(UI_UP_TO_DATE),VERSION);
        MessageBoxW(win,text,PRODUCT,MB_ICONINFORMATION);
    } else {
        swprintf(text,ARRAYSIZE(text),tr(UI_UPDATE_PROMPT),available,VERSION);
        if(MessageBoxW(win,text,PRODUCT,MB_YESNO|MB_ICONINFORMATION|MB_DEFBUTTON2)==IDYES)
            open_release();
    }
}
static HMENU updates_menu(void) {
    HMENU m=CreatePopupMenu();
    if(!m) return NULL;
    if(available[0]) {
        wchar_t text[112];
        swprintf(text,ARRAYSIZE(text),tr(UI_OPEN_RELEASE),available);
        AppendMenuW(m,MF_STRING,ID_RELEASE,text);
    }
    AppendMenuW(m,MF_STRING|(versionThread?MF_GRAYED:0),ID_CHECK,tr(versionThread?UI_CHECKING:UI_CHECK_NOW));
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,MF_STRING|(dailyCheck?MF_CHECKED:0),ID_DAILY,tr(UI_AUTO_CHECK));
    return m;
}
