// SPDX-License-Identifier: GPL-3.0-only
#ifndef S1_USB_H
#define S1_USB_H
#include <libusb.h>
#include "lcd.h"
struct panel { libusb_device_handle *handle; uint8_t out; unsigned timeout_ms; };
int panel_open(struct panel *p, libusb_context *ctx);
int panel_send(void *ctx, uint8_t *data);
void panel_close(struct panel *p);
#endif
