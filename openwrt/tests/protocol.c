#include "lcd.h"
#include <assert.h>
#include <stdio.h>
static int count, fail;
static int capture(void *ctx, uint8_t *report)
{
    (void)ctx;
    ++count;
    if (fail) return count==fail ? -9 : 0;
    return fwrite(report,1,S1_REPORT,stdout)==S1_REPORT ? 0 : -1;
}
int main(void)
{
    static uint16_t frame[S1_PIXELS];
    for (unsigned i=0;i<S1_PIXELS;i++) frame[i]=(i*173u+97u)&65535;
    for (fail=1;fail<=28;fail++) {
        count=0;
        assert(s1_start(capture,NULL,frame)==-9 && count==fail);
    }
    fail=count=0;
    assert(!s1_start(capture,NULL,frame) && count==28);
    struct tm now={.tm_hour=23,.tm_min=59,.tm_sec=48};
    assert(!s1_heartbeat(capture,NULL,&now) && count==29);
    static uint16_t zero[S1_PIXELS];
    assert(!s1_update(capture,NULL,frame,frame) && count==29);
    assert(!s1_update(capture,NULL,zero,frame));
    zero[319*170]=0x1234;
    static uint16_t blank[S1_PIXELS];
    assert(!s1_update(capture,NULL,blank,zero));
    return fflush(stdout);
}
