/* Keep these checks independent of the test machine's display language. */
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
#include "app.h"
#define PRODUCT L"Steam Controller Desktop"
#include "ui_language.h"

static void check_formats(const wchar_t *a,const wchar_t *b) {
    for(;;) {
        a=wcschr(a,L'%');
        b=wcschr(b,L'%');
        if(!a || !b) { assert(!a && !b); return; }
        ++a; ++b;
        if(*a==L'l') { assert(*b==L'l'); ++a; ++b; }
        assert(*a && *a==*b && wcschr(L"%sud",*a));
        ++a; ++b;
    }
}
int main(void) {
    assert(launch_options(0x0419,0,NULL).language==UI_RU);
    assert(launch_options(0x0819,0,NULL).language==UI_RU);
    assert(launch_options(0x0409,0,NULL).language==UI_EN);
    assert(launch_options(0x0407,0,NULL).language==UI_EN);
    assert(launch_options(0,0,NULL).language==UI_EN);
    wchar_t *a[]={L"app.exe",L"--show",L"--lang=EN",L"--check-link"};
    LaunchOptions en=launch_options(0x0419,4,a);
    assert(en.language==UI_EN && en.show && en.checkLink);
    wchar_t *b[]={L"app.exe",L"--lang=ru",L"--show"};
    LaunchOptions ru=launch_options(0x0409,3,b);
    assert(ru.language==UI_RU && ru.show && !ru.checkLink);
    wchar_t *c[]={L"--lang=en",L"--tray",L"--lang=english",L"xx--show"};
    LaunchOptions tray=launch_options(0x0419,4,c);
    assert(tray.language==UI_RU && !tray.show && !tray.checkLink);
    for(int id=0;id<UI_COUNT;id++) {
        uiLanguage=UI_EN; const wchar_t *english=tr((TextId)id);
        uiLanguage=UI_RU; const wchar_t *russian=tr((TextId)id);
        assert(english && *english && russian && *russian);
        for(const wchar_t *p=english;*p;p++) assert(*p<0x400 || *p>0x4ff);
        check_formats(english,russian);
    }
    assert(!wcscmp(tr(UI_SETTINGS),L"Настройки"));
    uiLanguage=UI_EN;
    assert(!wcscmp(tr(UI_SETTINGS),L"Settings"));
    printf("PASS: %d pairs of UI labels, format strings, language detection and launch flags.\n",UI_COUNT);
    return 0;
}
