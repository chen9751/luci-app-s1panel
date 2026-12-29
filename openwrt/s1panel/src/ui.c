#include "ui.h"
#include <string.h>

struct icon { int w, h; const uint16_t *rgb; };
struct glyph { int w, h, top; const uint8_t *alpha; };
#include "assets.inc"

int s1_icon(int code, int day)
{
    return code>=0 && code<100 && (day==0 || day==1) ? weather[code][day] : 0;
}

void s1_render(uint16_t frame[S1_PIXELS], int code, int day, int temp)
{
    memset(frame, 0, S1_PIXELS * sizeof(*frame));
    int digits[4], n = 0;
    if (temp < -99 || temp > 99) {
        digits[n++] = 10;
        digits[n++] = 10;
    } else {
        if (code >= 0 && code < 100 && (day == 0 || day == 1)) {
            const struct icon *im = &icons[weather[code][day]];
            int x = (170 - im->w) / 2, y = (160 - im->h) / 2;
            for (int r = 0; r < im->h; r++)
                memcpy(frame + (y+r)*170+x, im->rgb+r*im->w, im->w*sizeof(uint16_t));
        }
        if (temp < 0) {
            digits[n++] = 10;
            temp = -temp;
        }
        if (temp >= 10) digits[n++] = temp / 10;
        digits[n++] = temp % 10;
    }
    digits[n++] = 11;
    for (int size = 0; size < 3; size++) {
        const struct glyph *font = fonts[size];
        int width = (n-1)*5, top = 160, bottom = -160;
        for (int i = 0; i < n; i++) {
            const struct glyph *g = &font[digits[i]];
            width += g->w;
            if (g->top < top) top = g->top;
            if (g->top + g->h > bottom) bottom = g->top + g->h;
        }
        if (width > 158 || bottom-top > 150) continue;
        int x = (170-width)/2, baseline = 160+(160-(bottom-top))/2-top;
        for (int i = 0; i < n; i++) {
            const struct glyph *g = &font[digits[i]];
            for (int r = 0; r < g->h; r++) {
                uint16_t *dst = frame + (baseline+g->top+r)*170+x;
                for (int c = 0; c < g->w; c++) {
                    unsigned a = g->alpha[r*g->w+c];
                    dst[c] = ((a>>3)<<11) | ((a>>2)<<5) | (a>>3);
                }
            }
            x += g->w + 5;
        }
        return;
    }
}
