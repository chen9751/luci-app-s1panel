// SPDX-License-Identifier: GPL-3.0-only
#include "usb.h"
enum { IFACE=1, TIMEOUT_MS=1000 };

static int find_endpoint(libusb_device *dev, uint8_t *out)
{
    struct libusb_config_descriptor *cfg;
    int rc = libusb_get_active_config_descriptor(dev,&cfg);
    if (rc) return rc;
    rc = LIBUSB_ERROR_NOT_FOUND;
    *out = 0;
    for (int i=0; i<cfg->bNumInterfaces; ++i) {
        const struct libusb_interface *iface = cfg->interface+i;
        for (int j=0; j<iface->num_altsetting; ++j) {
            const struct libusb_interface_descriptor *alt = iface->altsetting+j;
            if (alt->bInterfaceNumber != IFACE || alt->bAlternateSetting ||
                alt->bInterfaceClass != LIBUSB_CLASS_HID) continue;
            rc = 0;
            for (int k=0; k<alt->bNumEndpoints; ++k) {
                const struct libusb_endpoint_descriptor *ep = alt->endpoint+k;
                if (!(ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) &&
                    (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_INTERRUPT) {
                    *out = ep->bEndpointAddress;
                    break;
                }
            }
        }
    }
    libusb_free_config_descriptor(cfg);
    return rc;
}

int panel_open(struct panel *p, libusb_context *ctx)
{
    libusb_device **list;
    ssize_t n = libusb_get_device_list(ctx,&list);
    if (n < 0) return (int)n;
    int rc = LIBUSB_ERROR_NO_DEVICE;
    for (ssize_t i=0; i<n; ++i) {
        struct libusb_device_descriptor d;
        if (libusb_get_device_descriptor(list[i],&d) ||
            d.idVendor != 0x04d9 || d.idProduct != 0xfd01) continue;
        rc = find_endpoint(list[i],&p->out);
        if (rc) continue;
        libusb_device_handle *h = NULL;
        rc = libusb_open(list[i],&h);
        if (rc) continue;
        rc = libusb_set_auto_detach_kernel_driver(h,1);
        if (rc == LIBUSB_ERROR_NOT_SUPPORTED) rc = 0;
        if (!rc) rc = libusb_claim_interface(h,IFACE);
        if (!rc) { p->handle=h; break; }
        libusb_close(h);
    }
    libusb_free_device_list(list,1);
    return rc;
}

void panel_close(struct panel *p)
{
    if (!p->handle) return;
    libusb_release_interface(p->handle,IFACE);
    libusb_close(p->handle);
    p->handle=NULL;
}

int panel_send(void *ctx, uint8_t *data)
{
    struct panel *p = ctx;
    int actual = 0;
    unsigned timeout=p->timeout_ms ? p->timeout_ms : TIMEOUT_MS;
    if (p->out) {
        int rc = libusb_interrupt_transfer(p->handle,p->out,data,S1_REPORT,&actual,timeout);
        if (rc) return rc;
    } else {
        // HID SET_REPORT, output type 2, unnumbered report.
        actual = libusb_control_transfer(p->handle,0x21,9,0x0200,IFACE,data,S1_REPORT,timeout);
        if (actual < 0) return actual;
    }
    return actual == S1_REPORT ? 0 : LIBUSB_ERROR_IO;
}
