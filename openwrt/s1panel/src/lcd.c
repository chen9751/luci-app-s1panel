// SPDX-License-Identifier: GPL-3.0-only
// Protocol port of lcd_device.js, Copyright (c) 2024-2025 Tomasz Jaworski.
#include "lcd.h"

static void be16(uint8_t *dst, unsigned value)
{
    dst[0] = value >> 8;
    dst[1] = value;
}

int s1_heartbeat(s1_write send, void *ctx, const struct tm *now)
{
    uint8_t report[S1_REPORT] = {0x55,0xa1,0xf2,now->tm_hour,now->tm_min,now->tm_sec};
    return send(ctx, report);
}

int s1_start(s1_write send, void *ctx, const uint16_t *frame)
{
    uint8_t report[S1_REPORT] = {0x55,0xa1,0xf1,2};
    int rc = send(ctx, report);
    if (rc) return rc;
    report[1] = 0xa3;
    for (unsigned off=0; off<S1_PIXELS*2; off+=4096) {
        unsigned len = S1_PIXELS*2-off;
        if (len > 4096) len = 4096;
        report[2] = !off ? 0xf0 : len < 4096 ? 0xf2 : 0xf1;
        report[3] = off/4096 + 1;
        // JS DataView uses a wrapping 16-bit offset. Length byte 8 is
        // overwritten by pixel 0, so only the high byte goes on the wire.
        be16(report+5,off);
        report[7] = len >> 8;
        for (unsigned i=0; i<len; i+=2) {
            unsigned k = (off+i)/2;
            unsigned x = S1_WIDTH-1-k/S1_HEIGHT, y = k%S1_HEIGHT;
            be16(report+8+i,frame[y*S1_WIDTH+x]);
        }
        // As in the original, reuse the report including unused tail padding.
        rc = send(ctx, report);
        if (rc) return rc;
    }
    return 0;
}
