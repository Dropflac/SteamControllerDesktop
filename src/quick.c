#include "quick.h"
#include <stdlib.h>

enum { A=1,B=2,Y=8,UP=1u<<13,DOWN=1u<<10,LEFT=1u<<12,RIGHT=1u<<11 };

static uint32_t direction(Sample s,uint32_t previous) {
    if(s.buttons&LEFT) return LEFT;
    if(s.buttons&RIGHT) return RIGHT;
    if(s.buttons&UP) return UP;
    if(s.buttons&DOWN) return DOWN;
    int x=abs(s.lx),y=abs(s.ly);
    uint32_t d=x>y?(s.lx<0?LEFT:RIGHT):(s.ly<0?DOWN:UP);
    return (x>y?x:y)>=(previous==d?11000:18000)?d:0;
}

static int move(int index,uint32_t d) {
    int col=index%3,row=index/3;
    if(d==LEFT || d==RIGHT) col=(col+(d==LEFT?2:1))%3;
    else row=(row+(d==UP?2:1))%3;
    return row*3+col;
}

static QuickOutput close_menu(QuickMenu *q,QuickAction action) {
    *q=(QuickMenu){0};
    return (QuickOutput){.consumes=true,.action=action};
}

static QuickOutput confirm_sleep(QuickMenu *q,uint64_t now,bool shown,
                                 uint32_t clicks,uint32_t edge,uint32_t d) {
    /* Y, release all buttons, then a fresh uninterrupted A press.
       A held during the transition must never put the machine to sleep. */
    if(!shown || d || clicks!=A) {
        q->armed=shown && !clicks && !d;
        q->holding=false;q->view.hold=0;
    } else if(q->armed && (edge&A)) {
        q->armed=false;q->holding=true;q->start=now;
    } else if(q->holding) {
        uint64_t elapsed=now-q->start;
        if(elapsed>=QUICK_SLEEP_MS) return close_menu(q,QUICK_SLEEP);
        q->view.hold=(unsigned)(elapsed*100/QUICK_SLEEP_MS);
    }
    return (QuickOutput){.consumes=true};
}

QuickOutput quick_step(QuickMenu *q,Sample s,uint64_t now,bool shown) {
    QuickView *v=&q->view;
    uint32_t clicks=s.buttons&(0xfffffu|PRESS_L|PRESS_R|PRESS_LT|PRESS_RT);
    if(s.lt>5000) clicks|=PRESS_LT;
    if(s.rt>5000) clicks|=PRESS_RT;
    bool gap=q->started && (now<q->last || now-q->last>200);
    uint32_t edge=q->started && !gap?clicks&~q->previous:0;
    q->previous=clicks;q->started=true;q->last=now;
    QuickOutput out={.consumes=true};

    /* Wait for the overlay to actually disappear, then leave time for DWM.
       Loss of focus or a missing acknowledgement cancels the shortcut. */
    if(q->capturing) {
        if(gap || now-q->start>800 || (clicks&B)) return close_menu(q,QUICK_NONE);
        if(!shown) q->hiddenAt=0;
        else if(!q->hiddenAt) q->hiddenAt=now;
        else if(now-q->hiddenAt>=50) return close_menu(q,QUICK_CAPTURE);
        return out;
    }

    if(!v->open) {
        /* Require a new, uninterrupted solo press. Reconnecting with L5
           already held or releasing another button cannot arm the menu. */
        if(gap || clicks!=REAR_L5 || direction(s,0) ||
           abs(s.stickX)>5000 || abs(s.stickY)>5000 ||
           ((s.buttons&PAD_R) && s.rightArea>=1800))
            q->timing=false;
        else if(edge&REAR_L5) {q->timing=true;q->start=now;}
        if(!q->timing || now-q->start<QUICK_OPEN_MS) return (QuickOutput){0};
        v->open=true;v->index=QUICK_KEYBOARD-1;
        q->visibleAt=now;q->timing=false;
        out.tick=true;
        return out;
    }
    if(gap) return close_menu(q,QUICK_NONE);
    if(edge&B) {
        if(!v->confirm) return close_menu(q,QUICK_NONE);
        v->confirm=false;v->hold=0;q->armed=q->holding=false;
        out.tick=true;
        return out;
    }
    if(!shown) {
        /* A hung/hidden window must not accept commands, even on repeat. */
        v->hold=0;q->holding=false;q->repeatAt=0;
        if(now-q->visibleAt>1100) return close_menu(q,QUICK_NONE);
    } else q->visibleAt=now;

    uint32_t d=direction(s,q->direction);
    if(v->confirm) return confirm_sleep(q,now,shown,clicks,edge,d);
    if(d && (d!=q->direction || (!(clicks&A) && now>=q->moveAt))) {
        v->index=move(v->index,d);
        q->moveAt=now+(d==q->direction?145:380);
        q->repeatAt=0;out.tick=true;
    }
    q->direction=d;
    uint32_t pressed=clicks&~(REAR_L5|LEFT|RIGHT|UP|DOWN);
    if(!shown || out.tick || pressed!=A) q->repeatAt=0;
    if(!shown || out.tick) return out;
    if((edge&Y) && !d && pressed==Y) {
        v->confirm=true;q->armed=false;out.tick=true;
        return out;
    }
    if(pressed!=A || (!(edge&A) && (!q->repeatAt || now<q->repeatAt))) return out;
    QuickAction action=(QuickAction)(v->index+1);
    if(action==QUICK_CAPTURE) {
        v->open=false;q->capturing=true;q->start=now;
        return out;
    }
    if(action==QUICK_KEYBOARD || action==QUICK_SWITCH || action==QUICK_DESKTOP)
        return close_menu(q,action);
    if(action==QUICK_LOUDER || action==QUICK_QUIETER)
        q->repeatAt=now+(q->repeatAt?100:360);
    out.action=action;out.tick=(edge&A)!=0;
    return out;
}
