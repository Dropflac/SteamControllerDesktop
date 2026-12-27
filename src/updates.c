#include "updates.h"
#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

#define RELEASES L"/Dropflac/SteamControllerDesktop/releases/"

/* Three canonical unsigned numbers. Reject signs, padding, prerelease
   suffixes, query strings and any characters outside the project format. */
static bool parse_version(const wchar_t *s,uint32_t parts[3]) {
    if(!s) return false;
    for(int i=0;i<3;i++) {
        if(*s<L'0' || *s>L'9') return false;
        if(*s==L'0' && s[1]>=L'0' && s[1]<=L'9') return false;
        uint32_t n=0;
        do {
            uint32_t digit=(uint32_t)(*s++-L'0');
            if(n>(UINT32_MAX-digit)/10) return false;
            n=n*10+digit;
        } while(*s>=L'0' && *s<=L'9');
        parts[i]=n;
        if(i<2 && *s++!=L'.') return false;
    }
    return *s==0;
}

static int release_status(const uint32_t local[3],const wchar_t *location,wchar_t latest[48]) {
    static const wchar_t prefix[]=L"https://github.com" RELEASES L"tag/v";
    const size_t n=sizeof prefix/sizeof *prefix-1;
    uint32_t remote[3];
    if(wcsncmp(location,prefix,n) || !parse_version(location+n,remote)) return -1;
    /* A valid version occupies at most 32 characters and one terminator. */
    wmemcpy(latest,location+n,wcslen(location+n)+1);
    for(int i=0;i<3;i++) {
        if(remote[i]!=local[i]) return remote[i]>local[i];
    }
    return 0;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

/* Read GitHub's latest release tag from the response headers only. Never
   follow a redirect or hand a server-provided URL to the browser. */
int check_release(const wchar_t *current,wchar_t latest[48]) {
    uint32_t local[3];
    latest[0]=0;
    if(!parse_version(current,local)) return -1;
    int result=-1;
    HINTERNET session=WinHttpOpen(L"SteamControllerDesktop",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET connection=NULL,request=NULL;
    if(!session) return -1;
    if(!WinHttpSetTimeouts(session,3500,3500,3500,5000)) goto done;
    connection=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!connection) goto done;
    request=WinHttpOpenRequest(connection,L"HEAD",RELEASES L"latest",NULL,
                               WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!request) goto done;
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES;
    DWORD limit=32768;
    if(!WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled) ||
       !WinHttpSetOption(request,WINHTTP_OPTION_MAX_RESPONSE_HEADER_SIZE,&limit,sizeof limit) ||
       !WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) ||
       !WinHttpReceiveResponse(request,NULL)) goto done;

    DWORD status=0,size=sizeof status;
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,
                            &status,&size,NULL) || (status!=302 && status!=307)) goto done;
    wchar_t location[160];
    size=sizeof location;
    DWORD index=0;
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,NULL,location,&size,&index) ||
       size>=sizeof location || size!=wcslen(location)*sizeof *location) goto done;
    /* Reject ambiguous responses containing another Location field. */
    size=0;
    if(WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,NULL,NULL,&size,&index) ||
       GetLastError()!=ERROR_WINHTTP_HEADER_NOT_FOUND) goto done;
    result=release_status(local,location,latest);
done:
    if(request) WinHttpCloseHandle(request);
    if(connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return result;
}
#endif
