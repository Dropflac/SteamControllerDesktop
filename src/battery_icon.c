#include "battery_icon.h"

/* A 16-unit grid keeps the outline, gap and fill separate even at 100% DPI.
   The dark outer rim and bright inner stroke work on both taskbar themes. */
static bool inside(float x,float y,float w,float h,float radius) {
    float dx=x<radius?radius-x:x>w-radius?x-w+radius:0;
    float dy=y<radius?radius-y:y>h-radius?y-h+radius:0;
    return dx*dx+dy*dy<=radius*radius;
}

/* Return the bolt or its contrasting outline, even over a partial fill. */
static unsigned lightning(float x,float y) {
    static const float points[][2]={{9,1},{4,9},{7,9},{5.5f,15},{11,7},{8,7}};
    bool lit=false,edge=false;
    for(int i=0,j=5;i<6;j=i++) {
        float ax=points[i][0],ay=points[i][1],bx=points[j][0],by=points[j][1];
        float dx=bx-ax,dy=by-ay;
        if((ay>y)!=(by>y) && x<ax+(y-ay)*dx/dy) lit=!lit;
        float t=((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy);
        t=t<0?0:t>1?1:t;
        float u=x-ax-t*dx,v=y-ay-t*dy;
        if(u*u+v*v<=0.64f) edge=true;
    }
    return lit?0xffed74:edge?0x0f151e:0;
}

static unsigned color_at(Battery b,float x,float y) {
    if(b.state==CHARGING) {
        unsigned bolt=lightning(x,y);
        if(bolt) return bolt;
    }
    unsigned ink=0x101c2a;
    unsigned color=b.percent<=10?0xff626e:b.percent<=20?0xffb74e:0x68e8ce;
    if(inside(x-2,y-4,10,8,1)) {
        float fill=b.percent*0.08f;
        if(b.percent && fill<0.5f) fill=0.5f;
        return x<3+fill && inside(x-3,y-5,8,6,0.5f)?color:ink;
    }
    if(inside(x-1,y-3,12,10,2) || inside(x-13,y-6,2.25f,4,0.6f)) return color;
    if(inside(x,y-2,14,12,3) || inside(x-12,y-5,4,6,1.5f)) return ink;
    return 0;
}

HICON make_battery_icon(Battery b,int size) {
    enum { MAX_SIZE=256, SAMPLES=4, COUNT=SAMPLES*SAMPLES };
    if(size<12 || size>MAX_SIZE || b.percent>100 ||
       (b.state!=ON_BATTERY && b.state!=CHARGING && b.state!=CHARGED)) return NULL;
    BITMAPINFO bi={0};
    bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),size,-size,1,32,BI_RGB,0,0,0,0,0};
    void *bits=NULL;
    HBITMAP image=CreateDIBSection(NULL,&bi,DIB_RGB_COLORS,&bits,NULL,0);
    if(!image) return NULL;
    DWORD *pixels=bits;
    BYTE mask[MAX_SIZE*MAX_SIZE/8]={0};
    int stride=((size+15)/16)*2; /* CreateBitmap pads scan lines to words. */
    float step=16.0f/(SAMPLES*size);
    for(int y=0;y<size;y++) for(int x=0;x<size;x++) {
        unsigned a=0,r=0,g=0,blue=0;
        for(int j=0;j<SAMPLES;j++) for(int i=0;i<SAMPLES;i++) {
            unsigned c=color_at(b,(x*SAMPLES+i+0.5f)*step,(y*SAMPLES+j+0.5f)*step);
            if(!c) continue;
            a+=255;r+=c>>16;g+=(c>>8)&255;blue+=c&255;
        }
        /* Divide by all samples, including transparent ones, to get
           premultiplied BGRA for the shell. */
        pixels[y*size+x]=((a/COUNT)<<24)|((r/COUNT)<<16)|((g/COUNT)<<8)|(blue/COUNT);
        if(!a) mask[y*stride+x/8]|=(BYTE)(0x80u>>(x%8));
    }
    HBITMAP mono=CreateBitmap(size,size,1,1,mask);
    HICON icon=NULL;
    if(mono) {
        ICONINFO ii={TRUE,0,0,mono,image};
        icon=CreateIconIndirect(&ii);
        DeleteObject(mono);
    }
    DeleteObject(image);
    return icon;
}
