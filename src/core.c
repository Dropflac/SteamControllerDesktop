#include "core.h"
#include <math.h>
#include <string.h>

bool supported(uint16_t vid,uint16_t pid) {
    return vid==VALVE && (pid==PUCK || pid==WIRED || pid==BLE || pid==NEREID);
}
bool matches(uint16_t vid,uint16_t pid,uint16_t page,uint16_t usage,int mi,int bytes) {
    if (!supported(vid,pid) || page!=0xff00 || usage!=1 ||
        bytes<46 || bytes>MAX_REPORT) return false;
    /* A path may omit its USB interface number. Require the exact
       controller usage in all cases. Never open dock or keyboard collections. */
    return (pid!=PUCK && pid!=NEREID) || mi==-1 || (mi>=2 && mi<=5);
}
static unsigned u16(const uint8_t *p) {return (unsigned)p[0]+256u*p[1];}
static int axis(const uint8_t *p) {
    int a=(int)u16(p);
    return a>=32768 ? a-65536 : a;
}
bool decode(const uint8_t *p,size_t n,Sample *s) {
    if (!p || !s || n<46 || n>MAX_REPORT ||
        (p[0]!=0x42 && p[0]!=0x45 && p[0]!=0x47)) return false;
    /* Byte zero is the report ID. The 0x47 layout adds a pad timestamp. */
    int extra=p[0]==0x47 ? 2 : 0;
    s->buttons=u16(p+2) | ((uint32_t)u16(p+4)<<16);
    s->lt=axis(p+6); s->rt=axis(p+8);
    s->lx=axis(p+10); s->ly=axis(p+12);
    s->stickX=axis(p+14); s->stickY=axis(p+16);
    s->leftY=axis(p+20+extra);
    s->rightX=axis(p+24+extra); s->rightY=axis(p+26+extra);
    s->rightArea=(int)u16(p+28+extra);
    return true;
}
bool decode_battery(const uint8_t *p,size_t n,Battery *out) {
    if(!p || !out || n<3 || n>MAX_REPORT || p[0]!=0x43 || p[2]>100) return false;
    if(p[1]!=ON_BATTERY && p[1]!=CHARGING && p[1]!=CHARGED) return false;
    *out=(Battery){p[1],p[2]};
    return true;
}
/* A receiver with no state stream is not a connected controller. On
   resuming after Steam, pause or a rescan, silently re-establish baseline. */
LinkEvent observe_link(LinkMonitor *m,bool monitoring,bool live,uint64_t now) {
    if(!monitoring) {
        *m=(LinkMonitor){.suspended=true};
        return LINK_QUIET;
    }
    if(m->suspended) {
        if(!m->deadline) m->deadline=now+2500;
        if(live || now>=m->deadline) *m=(LinkMonitor){.connected=live};
        return LINK_QUIET;
    }
    if(live==m->connected) m->deadline=0;
    else if(!m->deadline) m->deadline=now+(live?250:1250);
    else if(now>=m->deadline) {
        m->connected=live;
        m->deadline=0;
        return live?LINK_UP:LINK_DOWN;
    }
    return LINK_QUIET;
}
bool lost_report(const uint8_t *p,size_t n) {
    return p && n>=2 && (p[0]==0x79 || p[0]==0x46) && p[1]==1;
}
bool make_feature(uint8_t *buf,size_t n) {
    if(!buf || n<6 || n>MAX_REPORT) return false;
    /* Volatile Lizard Mode Off, not a persistent profile or a firmware update. */
    memset(buf,0,n); buf[0]=1;buf[1]=0x87;buf[2]=3;buf[3]=9;
    return true;
}
bool expired(const Owner *o,uint64_t now) {
    return o->slot>=0 && now-o->last>=STALE_MS;
}
bool claim(Owner *o,int id,uint64_t now) {
    if (o->slot>=0 && o->slot!=id) return false;
    o->slot=id; o->last=now;
    return true;
}

static int take(double *rest,double delta) {
    *rest+=delta;
    int i=(int)*rest;
    *rest-=i;
    return i;
}
static bool pull(bool down,int a,bool click) {
    return click || a>=(down?8700:12800);
}
/* Use only the end of the swipe. A lift often reports (0,0), and a
   single jumping sample at the edge must not launch the pointer. */
static void launch(Trackball *ball,bool scroll) {
    if(ball->count<3) return;
    const Contact *end=&ball->path[(ball->next+TRACK_SAMPLES-1)%TRACK_SAMPLES];
    const Contact *start=end;
    unsigned span=0;
    for(unsigned i=1;i<ball->count;i++) {
        const Contact *p=&ball->path[(ball->next+TRACK_SAMPLES-1-i)%TRACK_SAMPLES];
        if(end->ms-p->ms>36) break;
        start=p; span=i;
    }
    double ms=end->ms-start->ms;
    if(span<2 || ms<14) return;
    double x=end->x-start->x,y=end->y-start->y;
    double dist=sqrt(x*x+y*y),speed=dist/ms;
    if(dist<2200 || speed<=78) return;
    const Contact *mid=&ball->path[(ball->next+TRACK_SAMPLES-1-span/2)%TRACK_SAMPLES];
    double progress=((mid->x-start->x)*x+(mid->y-start->y)*y)/(dist*dist);
    if(progress<0.14 || progress>0.86) return;
    /* Smooth onset above the precision range. Limit even a very fast flick. */
    if(scroll) {
        /* Stay in raw pad units until the normal wheel scale/inversion. */
        double v=speed-78;
        if(v>320) v=320;
        ball->vx=0; ball->vy=v*y/dist;
        ball->duration=240+0.5*v;
    } else {
        double v=(speed-78)*0.024;
        if(v>7.5) v=7.5;
        ball->vx=v*x/dist; ball->vy=-v*y/dist;
        ball->duration=150+24*v;
    }
    ball->elapsed=0;
}
static double trackball(Trackball *ball,Contact point,double dt,bool down,
                        bool wasDown,bool blocked,bool scroll) {
    if(down && !wasDown) {
        ball->count=0;
        ball->blocked=false;
    } else if(dt<0 || dt>36) blocked=true;
    if(down || blocked) {
        ball->duration=0;
        /* A click or drag invalidates this entire contact, even if the
           button is released a few frames before the finger. */
        ball->blocked|=blocked;
        if(down && !ball->blocked) {
            ball->path[ball->next]=point;
            ball->next=(ball->next+1)%TRACK_SAMPLES;
            if(ball->count<TRACK_SAMPLES) ball->count++;
        }
        return 0;
    }
    if(wasDown && !ball->blocked) launch(ball,scroll);
    if(ball->duration<=0) return 0;
    /* Integrate quadratic braking over the actual HID interval. */
    double a=1-ball->elapsed/ball->duration;
    ball->elapsed+=dt;
    double b=1-ball->elapsed/ball->duration;
    if(b<0) b=0;
    double scale=ball->duration*(a*a*a-b*b*b)/3;
    if(b==0) ball->duration=0;
    return scale;
}
/* A moving dead band absorbs contact jitter. Slow, cumulative movement
   crosses the band even when every individual report is tiny. */
static int steady_axis(int *anchor,int value) {
    const int radius=360;
    int delta=value-*anchor;
    int move=delta>radius?delta-radius:delta<-radius?delta+radius:0;
    *anchor+=move;
    return move;
}
/* Estimate speed in pad units/ms. A short time-weighted average keeps
   repeated coordinates and uneven HID intervals from changing the gain
   on every packet. Apply it only to direct scroll, never to the coast. */
static double scroll_gain(Mapper *m,int y,double dt) {
    double span=m->rateWindow+dt;
    if(span<1) span=1;
    m->scrollRate=(m->rateWindow*m->scrollRate+fabs((double)y))/span;
    m->rateWindow=span<16?span:16;
    if(m->scrollRate<=60) return 0.85;
    if(m->scrollRate>=135) return 1;
    return 0.85+0.15*(m->scrollRate-60)/75;
}
/* Direct right pad, tuned against SteamlessController 1.25 at 85%.
   Keep fractional travel across swipes, independent of the right stick. */
static int direct_pixels(float *rest,int delta,float gain) {
    *rest+=delta*gain;
    int n=(int)*rest;
    *rest-=n;
    return n;
}
static bool confirmed(bool value,bool *state,int *frames,int required) {
    if(value==*state) *frames=0;
    else if(++*frames>=required) {
        *state=value;
        *frames=0;
        return true;
    }
    return false;
}
static bool direct_pad(Mapper *m,Sample s,int speed,double ms,bool same,bool reset,Motion *out) {
    DirectPad *d=&m->direct;
    bool touch=(s.buttons&PAD_R)!=0;
    bool raw=(s.buttons&PRESS_R)!=0 || (touch && s.rightArea>=1800);
    /* A delayed press must not escape the normal reconnect guard. */
    if(reset) *d=(DirectPad){.enabled=true,.blocked=raw};
    if(!raw) d->blocked=false;
    if(same) {
        float gain=0.01125f*(0.85f*speed/40.0f);
        out->dx=direct_pixels(&d->subX,s.rightX-m->prev.rightX,gain);
        out->dy=direct_pixels(&d->subY,m->prev.rightY-s.rightY,gain);
    }
    /* Debounce the button separately from the tactile edges. */
    confirmed(raw && !d->blocked,&d->pressed,&d->buttonFrames,2);
    out->click=confirmed(d->pressed,&d->feedbackDown,&d->feedbackFrames,d->pressed?2:4);
    if(out->click) {
        d->nextTickMs=ms+50;
        if(!d->feedbackDown) d->releaseDelay=45;
    }
    if(touch && !same) d->contactDelay=12;
    if(d->contactDelay) --d->contactDelay;
    if(d->releaseDelay) --d->releaseDelay;
    if(!same || out->click) {
        d->x=s.rightX; d->y=s.rightY;
        d->distance=0; d->idle=0;
        return d->pressed;
    }
    if(d->contactDelay || d->pressed || d->feedbackDown || d->blocked) return d->pressed;
    double x=s.rightX-d->x,y=s.rightY-d->y;
    double step=sqrt(x*x+y*y);
    if(!d->releaseDelay && s.rightArea<=900 && step<=4000) {
        if(step<45) {
            if(++d->idle<30) return false;
            d->idle=0;
            d->distance=0;
        } else {
            d->idle=0;
            d->distance+=step;
            if(d->distance>=6500) {
                d->distance=6500;
                if(ms>=d->nextTickMs) {
                    out->tick=true;
                    d->distance=0;
                    d->nextTickMs=ms+50;
                }
            }
        }
    }
    d->x=s.rightX; d->y=s.rightY;
    return false;
}
Motion map_sample(Mapper *m,Sample s,Sensitivity cfg,double ms) {
    Motion out={0};
    const uint32_t b=s.buttons;
    double dt=ms-m->lastMs;
    bool continuous=m->started && dt>=0 && dt<100;
    bool changed=cfg.directRight!=m->direct.enabled;
    if(changed) {
        m->direct=(DirectPad){0};
        m->ball=(Trackball){0};
        m->xRest=m->yRest=0;
    }
    bool sameTouch=continuous && !changed && (b & m->prev.buttons & PAD_R);
    bool padButton=cfg.directRight
        ? direct_pad(m,s,cfg.speed,ms,sameTouch,!continuous || changed,&out)
        : (b&PRESS_R)!=0;
    m->rtDown=pull(m->rtDown,s.rt,(b&PRESS_RT)!=0);
    m->ltDown=pull(m->ltDown,s.lt,(b&PRESS_LT)!=0);
    int held=0;
    if (m->rtDown || padButton || (b&1u)) held|=LMB;
    if (m->ltDown || (b&2u)) held|=RMB;
    if (b&PRESS_L) held|=MMB;
    if (b&SHOULDER_L) held|=BACK_BTN;
    if (b&SHOULDER_R) held|=NEXT_BTN;
    /* A reconnect during a drag must never start a fresh click. */
    if (!m->started) m->heldBack=held;
    m->heldBack &= held;
    out.held=held & ~m->heldBack;
    double dx=0,dy=0;
    bool jump=false,scrollJump=false;
    if (!continuous) m->xRest=m->yRest=m->wRest=0;
    bool pressChanged=((b^m->prev.buttons)&PRESS_R)!=0;
    if(!cfg.directRight) out.click=continuous && !changed && pressChanged && ((b|m->prev.buttons)&PAD_R);
    if(cfg.directRight || !sameTouch || pressChanged) {
        m->aimX=m->pressX=m->tickX=s.rightX;
        m->aimY=m->pressY=m->tickY=s.rightY;
        m->padDrag=false;
    } else {
        int x=s.rightX-m->prev.rightX, y=m->prev.rightY-s.rightY;
        /* Pressing the pad shifts the contact centre. Wait for deliberate
           travel, then use incremental deltas without a catch-up jump. */
        if(x < -29000 || x > 29000 || y < -29000 || y > 29000) {
            jump=true;
            m->aimX=m->pressX=m->tickX=s.rightX;
            m->aimY=m->pressY=m->tickY=s.rightY;
        } else if((b&PRESS_R) && !m->padDrag && !m->rtDown && !(b&1u)) {
            int px=s.rightX-m->pressX,py=s.rightY-m->pressY;
            m->padDrag=px < -3200 || px > 3200 || py < -3200 || py > 3200;
            m->tickX=s.rightX; m->tickY=s.rightY;
        } else {
            if(held) {
                m->aimX=s.rightX; m->aimY=s.rightY;
            } else {
                x=steady_axis(&m->aimX,s.rightX);
                y=-steady_axis(&m->aimY,s.rightY);
            }
            dx=x*0.024; dy=y*0.024;
            int tx=s.rightX-m->tickX,ty=s.rightY-m->tickY;
            if(tx < -520 || tx > 520 || ty < -520 || ty > 520) {
                out.tick=true;
                m->tickX=s.rightX; m->tickY=s.rightY;
            }
        }
    }
    /* Time-based stick motion. Separate radial dead zone and progressive curve. */
    double sx=s.stickX/32768.0,sy=-s.stickY/32768.0;
    double length=sqrt(sx*sx+sy*sy);
    if (continuous && length>0.17) {
        double f=((length>1?1:length)-0.17)/0.83;
        double scale=f*(0.14+0.86*f)*1.45*(dt>32?32:dt)/length;
        dx+=sx*scale;dy+=sy*scale;
    }
    bool busy=held || length>0.17;
    bool moving=m->ball.duration>0;
    double scale=trackball(&m->ball,(Contact){ms,s.rightX,s.rightY},dt,
        b&PAD_R,m->prev.buttons&PAD_R,cfg.directRight || cfg.noGlide || busy || (b&PAD_L) || jump,false);
    if(moving && !scale && !m->ball.duration) m->xRest=m->yRest=0;
    dx+=m->ball.vx*scale; dy+=m->ball.vy*scale;

    double wheel=0;
    bool sameLeft=continuous && (b & m->prev.buttons & PAD_L);
    if(sameLeft) {
        int y=s.leftY-m->prev.leftY;
        scrollJump=y < -29000 || y > 29000;
        if(!scrollJump) wheel=y*scroll_gain(m,y,dt);
    } else if(b&PAD_L) m->wRest=0;
    if(!sameLeft || scrollJump || dt>36) {
        m->scrollRate=m->rateWindow=0;
        m->scrollTickY=s.leftY;
    } else if((b|m->prev.buttons)&PRESS_L) {
        m->scrollTickY=s.leftY;
    } else {
        int travel=s.leftY-m->scrollTickY;
        if(travel>=780 || travel<=-780) {
            out.scrollTick=true;
            m->scrollTickY=s.leftY;
        }
    }
    double coast=trackball(&m->scrollBall,(Contact){ms,0,s.leftY},dt,
        b&PAD_L,m->prev.buttons&PAD_L,cfg.noScrollGlide || busy || (b&PAD_R) || scrollJump,true);
    wheel+=m->scrollBall.vy*coast;
    out.wheel=take(&m->wRest,(cfg.reverse?-1:1)*wheel*(cfg.scroll/100.0)/5800.0);
    if(!(b&PAD_L) && !m->scrollBall.duration) m->wRest=0;
    if (!(b&PAD_R) && length<=0.17 && !m->ball.duration && !dx && !dy)
        m->xRest=m->yRest=0;
    out.dx+=take(&m->xRest,dx*(cfg.speed/100.0));
    out.dy+=take(&m->yRest,dy*(cfg.speed/100.0));
    m->prev=s; m->lastMs=ms; m->started=true;
    return out;
}
