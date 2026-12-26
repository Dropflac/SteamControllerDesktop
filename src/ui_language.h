/* UI thread only. Input layout is independent (see keys.c). */
#ifndef SCD_UI_LANGUAGE_H
#define SCD_UI_LANGUAGE_H

typedef enum { UI_EN, UI_RU } UiLanguage;
typedef struct { UiLanguage language; bool show,checkLink; } LaunchOptions;

static LaunchOptions launch_options(LANGID displayLanguage,int argc,wchar_t *const *argv) {
    LaunchOptions options={.language=PRIMARYLANGID(displayLanguage)==LANG_RUSSIAN?UI_RU:UI_EN};
    for(int k=1;k<argc;k++) {
        const wchar_t *arg=argv[k];
        if(!_wcsicmp(arg,L"--lang=en")) options.language=UI_EN;
        else if(!_wcsicmp(arg,L"--lang=ru")) options.language=UI_RU;
        else if(!_wcsicmp(arg,L"--show")) options.show=true;
        else if(!_wcsicmp(arg,L"--check-link")) options.checkLink=true;
    }
    return options;
}

/* Generate IDs and translations from one catalog. Reused labels have
   the same spelling in owner-drawn controls, native HWNDs and menus. */
typedef enum {
#define UI_TEXT(name,en,ru) UI_##name,
#include "ui_strings.inc"
#undef UI_TEXT
    UI_COUNT
} TextId;

static UiLanguage uiLanguage;
static const wchar_t *tr(TextId id) {
    static const wchar_t *const labels[UI_COUNT][2]={
#define UI_TEXT(name,en,ru) [UI_##name]={en,ru},
#include "ui_strings.inc"
#undef UI_TEXT
    };
    return labels[id][uiLanguage];
}
#endif
