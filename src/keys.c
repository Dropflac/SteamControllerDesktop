/* One keyboard. Navigation and drawing share the same row geometry.
   A vertical move keeps its horizontal anchor across wide keys. */
#include "keys.h"

enum { UP=1u<<13,DOWN=1u<<10,LEFT=1u<<12,RIGHT=1u<<11,DIRS=UP|DOWN|LEFT|RIGHT };
int key_columns(int row) {
    static const int counts[]={14,14,13,12,6};
    return row>=0 && row<KEY_ROWS?counts[row]:0;
}
int key_edge(int row,int col) {
    static const int inset[]={2,4,5,8};
    static const int bottom[]={0,6,36,41,46,51,56};
    if(col<=0) return 0;
    if(col>=key_columns(row)) return KEY_UNITS;
    return row==4?bottom[col]:inset[row]+4*(col-1);
}
int key_value(KeyView v,int row,int col) {
    static const wchar_t *const map[][4]={
        {L"`1234567890-=",L"qwertyuiop[]\\",L"asdfghjkl;'",L"zxcvbnm,./"},
        {L"~!@#$%^&*()_+",L"QWERTYUIOP{}|",L"ASDFGHJKL:\"",L"ZXCVBNM<>?"},
        {L"ё1234567890-=",L"йцукенгшщзхъ\\",L"фывапролджэ",L"ячсмитьбю."},
        {L"Ё!\"№;%:?*()_+",L"ЙЦУКЕНГШЩЗХЪ/",L"ФЫВАПРОЛДЖЭ",L"ЯЧСМИТЬБЮ,"}
    };
    static const int bottom[]={KEY_LANG,KEY_SPACE,KEY_LEFT,KEY_RIGHT,KEY_PASTE,KEY_POSITION};
    if(col<0 || col>=key_columns(row)) return 0;
    if(row==4) return bottom[col];
    if(!row && col==13) return KEY_ERASE;
    if(row==1 && !col) return KEY_TAB;
    if(row==2 && !col) return KEY_CAPS;
    if(row==2 && col==12) return KEY_ENTER;
    if(row==3 && (col==0 || col==11)) return KEY_SHIFT;
    int index=col-(row!=0),lang=v.ru?2:0;
    wchar_t c=map[lang][row][index];
    bool letter=(c>=L'a' && c<=L'z') || (c>=L'а' && c<=L'я') || c==L'ё';
    return map[lang+(v.shift!=(v.caps && letter))][row][index];
}
static void center(KeyBoard *k) {
    int r=k->view.row,c=k->view.col;
    k->anchor=(key_edge(r,c)+key_edge(r,c+1))/2;
}
void keys_open(KeyBoard *k) {
    *k=(KeyBoard){.started=true,.view={.open=true,.row=2,.col=5}};
    center(k);
}
static void move(KeyBoard *k,uint32_t d) {
    KeyView *v=&k->view;
    if(d==LEFT || d==RIGHT) {
        int count=key_columns(v->row);
        v->col=(v->col+(d==LEFT?count-1:1))%count;
        center(k);
    } else {
        v->row=(v->row+(d==UP?KEY_ROWS-1:1))%KEY_ROWS;
        v->col=0;
        while(v->col+1<key_columns(v->row) && key_edge(v->row,v->col+1)<=k->anchor) ++v->col;
    }
    v->flash=false;
}
static uint32_t direction(uint32_t b) {
    if(b&LEFT) return LEFT;
    if(b&RIGHT) return RIGHT;
    if(b&UP) return UP;
    return b&DOWN;
}
KeyOutput keys_step(KeyBoard *k,Sample s,uint64_t now) {
    enum { BTN_A=1,BTN_B=2,BTN_X=4,BTN_Y=8 };
    KeyOutput out={0};
    uint32_t b=s.buttons;
    if(s.rt>=(k->trigger?8700:12800)) b|=PRESS_RT;
    if(s.lt>=(k->leftTrigger?8700:12800)) b|=PRESS_LT;
    k->trigger=(b&PRESS_RT)!=0;k->leftTrigger=(b&PRESS_LT)!=0;
    uint32_t edge=k->started?b&~k->previous:0;
    k->previous=b;k->started=true;
    KeyView *v=&k->view;
    if(!v->open) {
        if(!(edge&BTN_X) || (b&(0xfffffu|PRESS_L|PRESS_R|PRESS_RT|PRESS_LT))!=BTN_X) return out;
        keys_open(k);
        out.consumes=true;
        return out;
    }
    out.consumes=true;
    if(edge&BTN_B) {
        *k=(KeyBoard){0};
        return out;
    }
    if(!k->armed) {
        k->armed=!(b&(BTN_X|BTN_A|BTN_Y|PRESS_R|PRESS_L|PRESS_RT));
        return out;
    }
    if(now>=k->flashUntil) v->flash=false;
    uint32_t d=direction(edge&DIRS);
    if(!d) d=(b&k->direction)?k->direction:direction(b);
    if(d && (d!=k->direction || now>=k->moveAt)) {
        move(k,d);
        k->moveAt=now+(d==k->direction?90:350);
    }
    k->direction=d;
    int code=0;
    if(!(b&BTN_X)) k->repeatAt=0;
    if(edge&BTN_X) {code=KEY_ERASE;k->repeatAt=now+480;}
    else if(k->repeatAt && now>=k->repeatAt) {code=KEY_ERASE;k->repeatAt=now+85;}
    else if(edge&BTN_Y) code=KEY_SPACE;
    else if(edge&PRESS_RT) code=KEY_ENTER;
    else if(edge&PRESS_LT) code=KEY_SHIFT;
    else if(edge&SHOULDER_R) code=KEY_LANG;
    else if(edge&SHOULDER_L) code=KEY_CAPS;
    else if(edge&BTN_A) {
        code=key_value(*v,v->row,v->col);
        v->flash=true;k->flashUntil=now+105;
    }
    switch(code) {
        case KEY_SHIFT:v->shift=!v->shift;break;
        case KEY_CAPS:v->caps=!v->caps;break;
        case KEY_LANG:v->ru=!v->ru;break;
        case KEY_POSITION:v->top=!v->top;break;
        default:out.code=code;if(code && code<KEY_SHIFT) v->shift=false;break;
    }
    return out;
}
