/* The default test never connects. Pass --live on Windows to send one HEAD. */
#include "../src/updates.c"
#include <stdio.h>
#include <string.h>

#define TAG L"https://github.com/Dropflac/SteamControllerDesktop/releases/tag/v"
#define CHECK(expr) do { if(!(expr)) { fprintf(stderr,"Failed at line %d: %s\n",__LINE__,#expr); return 1; } } while(0)

int main(int argc,char **argv) {
    wchar_t latest[48]={0};
    uint32_t local[3];
    CHECK(parse_version(L"1.9.9",local));
    CHECK(release_status(local,TAG L"1.9.9",latest)==0 && !wcscmp(latest,L"1.9.9"));
    CHECK(release_status(local,TAG L"0.99.99",latest)==0 && !wcscmp(latest,L"0.99.99"));
    CHECK(release_status(local,TAG L"1.8.99",latest)==0);
    CHECK(release_status(local,TAG L"1.9.8",latest)==0);
    CHECK(release_status(local,TAG L"1.9.10",latest)==1);
    CHECK(release_status(local,TAG L"1.10.0",latest)==1);
    CHECK(release_status(local,TAG L"2.0.0",latest)==1);
    CHECK(release_status(local,TAG L"4294967295.4294967295.4294967295",latest)==1);
    static const wchar_t *const bad[]={
        L"",L"2.0.0",L"http://github.com" RELEASES L"tag/v2.0.0",
        L"https://github.com.example" RELEASES L"tag/v2.0.0",
        L"https://github.com/Other/SteamControllerDesktop/releases/tag/v2.0.0",
        L"https://github.com" RELEASES L"tag/2.0.0",TAG,TAG L"1",TAG L"1.2",
        TAG L".1.2",TAG L"1..2",TAG L"1.2.",TAG L"1.2.3.4",TAG L"1.2.3-rc",
        TAG L"+2.0.0",TAG L"0.3.-1",TAG L" 2.0.0",TAG L"2.0.0 ",
        TAG L"00.1.0",TAG L"2.00.0",TAG L"2.0.01",TAG L"2.0.0?x",TAG L"2.0.0/next",
        TAG L"2.0.0\n",TAG L"4294967296.0.0",TAG L"1.4294967296.2",TAG L"0.0.4294967296"
    };
    for(size_t i=0;i<sizeof bad/sizeof *bad;i++) CHECK(release_status(local,bad[i],latest)==-1);
    puts("Updates offline: numeric versions, strict GitHub tag, malformed input and overflow OK");
#ifdef _WIN32
    CHECK(check_release(L"bad",latest)==-1 && !*latest);
    if(argc==2 && !strcmp(argv[1],"--live")) {
        int result=check_release(L"0.4.1",latest);
        printf("GitHub HTTPS HEAD: current=0.4.1 latest=%ls status=%d\n",latest,result);
        CHECK(result>=0 && parse_version(latest,local));
        return 0;
    }
#else
    (void)argv;
#endif
    return argc!=1;
}
