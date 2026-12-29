#include "ui.h"
#include <string.h>

struct icon { int w, h; const uint16_t *rgb; };
struct glyph { int w, h, top; const uint8_t *alpha; };
#include "assets.inc"

int s1_icon(int code, int day)
{
    return code>=0 && code<100 && (day==0 || day==1) ? weather[code][day] : 0;
}

static int limit(int v,int lo,int hi) { return v<lo?lo:v>hi?hi:v; }
static int scale(int v,int pct) { return (v*pct+50)/100; }

// Fixed-point bilinear sampling. Interpolate packed channels independently.
static int mix(int a,int b,int f) { return (a*(256-f)+b*f+128)>>8; }
static int sample(int a,int b,int c,int d,int u,int v)
{
    return mix(mix(a,b,u),mix(c,d,u),v);
}

static void blit(uint16_t *dst,int x,int y,int w,int h,int sw,int sh,
                 const uint16_t *rgb,const uint8_t *alpha)
{
    for (int j=0;j<h;j++) {
        int sy=j*(sh-1)*256/(h-1), v=sy&255;
        int row=(sy>>8)*sw, below=row+(row<(sh-1)*sw?sw:0);
        for (int i=0;i<w;i++) {
            int sx=i*(sw-1)*256/(w-1), u=sx&255;
            int l=sx>>8, r=l+(l<sw-1);
            int a=row+l,b=row+r,c=below+l,d=below+r;
            unsigned px;
            if (alpha) {
                unsigned k=sample(alpha[a],alpha[b],alpha[c],alpha[d],u,v);
                px=((k>>3)<<11)|((k>>2)<<5)|(k>>3);
            } else {
                int A=rgb[a], B=rgb[b], C=rgb[c], D=rgb[d];
                px=(sample(A>>11,B>>11,C>>11,D>>11,u,v)<<11) |
                   (sample((A>>5)&63,(B>>5)&63,(C>>5)&63,(D>>5)&63,u,v)<<5) |
                   sample(A&31,B&31,C&31,D&31,u,v);
            }
            dst[(y+j)*170+x+i]=px;
        }
    }
}

void s1_draw(uint16_t frame[S1_PIXELS], int code, int day, int temp, const struct s1_layout *o)
{
    memset(frame,0,S1_PIXELS*sizeof(*frame));
    int digits[4], n=0;
    if (temp < -99 || temp > 99) {
        digits[n++]=10;
        digits[n++]=10;
    } else {
        const struct icon *im=&icons[s1_icon(code,day)];
        if (im->rgb) {
            int pct=limit(o->icon_scale,60,100);
            if (code==0) pct=limit(pct+(day?5:9),60,100);
            if (code==3) pct-=2;
            int w=scale(im->w,pct), h=scale(im->h,pct);
            int x=limit((170-w)/2+o->icon_x,6,164-w);
            int lift=(code>=51 && code<=99)?4:0;
            int y=limit((160-h)/2+o->icon_y-lift,4,156-h);
            blit(frame,x,y,w,h,im->w,im->h,im->rgb,NULL);
        }
        if (temp<0) { digits[n++]=10; temp=-temp; }
        if (temp>=10) digits[n++]=temp/10;
        digits[n++]=temp%10;
    }
    digits[n++]=11;
    const struct glyph *font=fonts[0];
    int gap=limit(o->gap,0,10), w[4],h[4],dy[4];
    // Preserve a common cap height for one and two digits. Scale down
    // only when the entire run (including minus and degree) will not fit.
    for (int pct=scale(80,limit(o->temp_scale,70,110));pct>=30;pct--) {
        int width=(n-1)*gap, top=160, bottom=-160;
        for (int i=0;i<n;i++) {
            const struct glyph *g=&font[digits[i]];
            int deg=digits[i]==11;
            int k=deg ? scale(pct,limit(o->degree_scale,50,100)) : pct;
            w[i]=scale(g->w,k);
            h[i]=scale(g->h,k);
            dy[i]=scale(98+g->top,pct)+(deg?o->degree_y:0);
            width+=w[i];
            if (dy[i]<top) top=dy[i];
            if (dy[i]+h[i]>bottom) bottom=dy[i]+h[i];
        }
        if (width>158) continue;
        int x=limit((170-width)/2+2+o->temp_x,6,164-width);
        int y=limit(240-pct/2+o->temp_y,164-top,316-bottom);
        for (int i=0;i<n;i++) {
            const struct glyph *g=&font[digits[i]];
            blit(frame,x,y+dy[i],w[i],h[i],g->w,g->h,NULL,g->alpha);
            x+=w[i]+gap;
        }
        return;
    }
}

void s1_render(uint16_t frame[S1_PIXELS],int code,int day,int temp)
{
    const struct s1_layout defaults=S1_DEFAULT_LAYOUT;
    s1_draw(frame,code,day,temp,&defaults);
}
