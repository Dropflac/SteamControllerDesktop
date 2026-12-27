/* Portable state machine only. No HID, Windows input or power functions. */
#include "quick.h"
#include <assert.h>
#include <stdio.h>

enum { A=1,B=2,Y=8,UP=1u<<13,DOWN=1u<<10,LEFT=1u<<12,RIGHT=1u<<11 };

static QuickOutput step(QuickMenu *q,unsigned ms,unsigned buttons,bool painted) {
    return quick_step(q,(Sample){.buttons=buttons},ms,painted);
}
static void open_menu(QuickMenu *q) {
    *q=(QuickMenu){0};
    assert(!step(q,0,0,false).consumes);
    for(unsigned t=100;t<700;t+=10) assert(!step(q,t,REAR_L5,false).consumes);
    assert(step(q,700,REAR_L5,false).tick);
    assert(q->view.open && q->view.index==4 && !q->view.confirm);
    assert(step(q,740,0,true).consumes);
}
static void activation(void) {
    QuickMenu q={0};
    for(unsigned t=0;t<=1000;t+=100) assert(!step(&q,t,REAR_L5,false).consumes);
    step(&q,1100,0,false);
    for(unsigned t=1200;t<=2000;t+=100)
        assert(!step(&q,t,t==1400?REAR_L5|A:REAR_L5,false).consumes);
    step(&q,2100,0,false);
    for(unsigned t=2200;t<=3000;t+=100) {
        Sample s={.buttons=REAR_L5,.rt=13000};
        assert(!quick_step(&q,s,t,false).consumes);
    }
    step(&q,3100,0,false);
    step(&q,3200,REAR_L5,false);
    for(unsigned t=3500;t<=4300;t+=100) assert(!step(&q,t,REAR_L5,false).consumes);
    open_menu(&q);
    assert(!step(&q,760,A,false).action);
    assert(!step(&q,780,A,true).action);
    assert(!step(&q,790,B,true).action && !q.view.open);
    open_menu(&q);
    for(unsigned t=800;t<=1900;t+=100) assert(!step(&q,t,Y,false).action);
    assert(!q.view.open);
}
static void navigation(void) {
    QuickMenu q;
    open_menu(&q);
    Sample right={.lx=23000},up={.ly=24000};
    assert(quick_step(&q,right,750,true).tick && q.view.index==5);
    right.lx=12500;
    assert(!quick_step(&q,right,900,true).tick);
    assert(!quick_step(&q,right,1050,true).tick);
    assert(quick_step(&q,right,1130,true).tick && q.view.index==3);
    assert(quick_step(&q,up,1150,true).tick && q.view.index==0);
    assert(step(&q,1180,LEFT,true).tick && q.view.index==2);
    assert(step(&q,1190,UP,true).tick && q.view.index==8);
    assert(step(&q,1200,DOWN,true).tick && q.view.index==2);
    assert(!step(&q,1230,A,false).action);
    assert(!step(&q,1260,A,true).action);
    step(&q,1290,0,true);
    assert(step(&q,1300,A,true).action==QUICK_LOUDER);
    assert(!step(&q,1450,A,true).action);
    assert(!step(&q,1600,A,true).action);
    assert(step(&q,1660,A,true).action==QUICK_LOUDER);
    assert(step(&q,1760,A,true).action==QUICK_LOUDER);
    assert(!step(&q,1860,A,false).action);
    assert(!step(&q,1960,A,true).action);
}
static void commands(void) {
    static const QuickAction actions[]={
        QUICK_QUIETER,QUICK_PLAY,QUICK_LOUDER,QUICK_PREVIOUS,QUICK_KEYBOARD,
        QUICK_NEXT,QUICK_SWITCH,QUICK_DESKTOP,QUICK_CAPTURE
    };
    QuickMenu q;
    for(int i=0;i<9;i++) {
        open_menu(&q);
        step(&q,770,i<3?UP:i>5?DOWN:0,true);
        step(&q,810,i%3==0?LEFT:i%3==2?RIGHT:0,true);
        step(&q,840,0,true);
        assert(q.view.index==i);
        QuickOutput out=step(&q,880,A,true);
        if(i==8) {
            assert(!q.view.open && q.capturing && !out.action);
            assert(!step(&q,940,0,false).action);
            assert(!step(&q,1020,0,true).action);
            assert(!step(&q,1069,0,true).action);
            out=step(&q,1070,0,true);
        }
        assert(out.action==actions[i] && out.consumes);
        assert(q.view.open==(i<6 && i!=4));
        if(q.view.open) assert(!step(&q,980,A,true).action);
    }
    open_menu(&q);
    step(&q,770,DOWN,true);step(&q,810,RIGHT,true);
    step(&q,840,0,true);step(&q,880,A,true);
    for(unsigned t=900;t<=1700;t+=100) assert(!step(&q,t,0,false).action);
    assert(!q.capturing && !q.view.open);
}
static void confirmation(void) {
    QuickMenu q;
    open_menu(&q);
    step(&q,760,Y,true);
    assert(q.view.confirm);
    /* A pressed before the confirmation was painted, without a release. */
    step(&q,780,0,false);
    for(unsigned t=800;t<=2500;t+=100) assert(!step(&q,t,A,true).action);
    assert(!q.view.hold);
    step(&q,2550,0,true);
    for(unsigned t=2600;t<=4000;t+=100) assert(!step(&q,t,A,true).action);
    assert(q.view.hold==93);
    assert(!step(&q,4100,A,false).action && !q.view.hold);
    assert(!step(&q,4200,A,true).action);
    step(&q,4250,0,true);step(&q,4300,A,true);
    assert(!step(&q,4400,A|B,true).action && q.view.open && !q.view.confirm);
    step(&q,4450,0,true);step(&q,4500,Y,true);step(&q,4600,0,true);
    for(unsigned t=4700;t<6200;t+=100) assert(!step(&q,t,A,true).action);
    assert(!step(&q,6199,A,true).action && q.view.hold==99);
    assert(step(&q,6200,A,true).action==QUICK_SLEEP && !q.view.open);
    assert(!step(&q,6250,A,true).action);
    open_menu(&q);
    step(&q,760,Y,true);step(&q,780,0,true);step(&q,800,A,true);
    assert(!step(&q,2300,A,true).action && !q.view.open);
}
int main(void) {
    activation();navigation();commands();confirmation();
    puts("PASS: L5, stick and D-pad, nine commands, hidden capture, volume repeat, guarded sleep (simulated).");
    return 0;
}
