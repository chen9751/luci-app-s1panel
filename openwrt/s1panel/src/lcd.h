// SPDX-License-Identifier: GPL-3.0-only
#ifndef S1_LCD_H
#define S1_LCD_H
#include "ui.h"
#include <time.h>
#define S1_REPORT 4104
#define S1_IDLE_MS 1600
typedef int (*s1_write)(void *, uint8_t *);
int s1_update(s1_write send, void *ctx, const uint16_t *old, const uint16_t *frame);
int s1_redraw(s1_write send, void *ctx, const uint16_t *frame);
int s1_start(s1_write send, void *ctx, const uint16_t *frame);
int s1_heartbeat(s1_write send, void *ctx, const struct tm *now);
#endif
