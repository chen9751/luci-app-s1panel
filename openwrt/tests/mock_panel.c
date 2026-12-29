#include "usb.h"
#include <stdio.h>
#include <stdlib.h>
int panel_open(struct panel *p,libusb_context *ctx)
{
    p->handle=(libusb_device_handle *)ctx;
    return 0;
}
void panel_close(struct panel *p) { p->handle=NULL; }
int panel_send(void *ctx,uint8_t *data)
{
    (void)ctx;
    if (data[1]==0xa2 && getenv("FAIL_PARTIAL")) return LIBUSB_ERROR_TIMEOUT;
    if (data[1]==0xa1 && data[2]==0xf2) puts("heartbeat");
    if (data[1]==0xa3 && data[2]==0xf2) puts("frame");
    fflush(stdout);
    return 0;
}
