// SPDX-License-Identifier: GPL-3.0-only
#include "usb.h"
#include <assert.h>
#include <stdio.h>
static int result, claimed, opened, method;
static char device, handle;
static libusb_device *devices[]={(libusb_device *)&device,NULL};
static struct libusb_endpoint_descriptor eps[]={
    {.bEndpointAddress=0x81,.bmAttributes=3},
    {.bEndpointAddress=0x02,.bmAttributes=3}
};
static struct libusb_interface_descriptor alt={
    .bInterfaceNumber=1,.bInterfaceClass=LIBUSB_CLASS_HID,
    .bNumEndpoints=2,.endpoint=eps
};
static struct libusb_interface iface={.altsetting=&alt,.num_altsetting=1};
static struct libusb_config_descriptor cfg={.bNumInterfaces=1,.interface=&iface};
ssize_t libusb_get_device_list(libusb_context *ctx,libusb_device ***list)
{ (void)ctx; *list=devices; return 1; }
void libusb_free_device_list(libusb_device **list,int unref)
{ assert(list==devices && unref); }
int libusb_get_device_descriptor(libusb_device *d,struct libusb_device_descriptor *desc)
{ assert(d==devices[0]); desc->idVendor=0x04d9; desc->idProduct=0xfd01; return 0; }
int libusb_get_active_config_descriptor(libusb_device *d,struct libusb_config_descriptor **c)
{ assert(d==devices[0]); *c=&cfg; return 0; }
void libusb_free_config_descriptor(struct libusb_config_descriptor *c) { assert(c==&cfg); }
int libusb_open(libusb_device *d,libusb_device_handle **h)
{ assert(d==devices[0] && !opened); opened=1; *h=(libusb_device_handle *)&handle; return 0; }
void libusb_close(libusb_device_handle *h)
{ assert(h && opened && !claimed); opened=0; }
int libusb_set_auto_detach_kernel_driver(libusb_device_handle *h,int enable)
{ assert(h && enable); return 0; }
int libusb_claim_interface(libusb_device_handle *h,int i)
{ assert(h && opened && !claimed && i==1); claimed=1; return 0; }
int libusb_release_interface(libusb_device_handle *h,int i)
{ assert(h && claimed && i==1); claimed=0; return 0; }
int libusb_interrupt_transfer(libusb_device_handle *h,unsigned char ep,unsigned char *data,
                              int len,int *actual,unsigned int timeout)
{
    assert(h && claimed && ep==2 && len==4104 && data[0]==0x55 && timeout==1000);
    method=1;
    *actual=result;
    return result<0 ? result : 0;
}
int libusb_control_transfer(libusb_device_handle *h,uint8_t type,uint8_t request,
                            uint16_t value,uint16_t index,unsigned char *data,
                            uint16_t len,unsigned int timeout)
{
    assert(h && claimed && type==0x21 && request==9 && value==0x200 && index==1);
    assert(len==4104 && data[0]==0x55 && timeout==1000);
    method=2;
    return result;
}
int main(void)
{
    struct panel p={0};
    uint8_t report[4104]={0x55};
    alt.bInterfaceNumber=0;
    assert(panel_open(&p,NULL)==LIBUSB_ERROR_NOT_FOUND && !opened);
    alt.bInterfaceNumber=1;
    for (int n=2;n>=1;n--) {
        alt.bNumEndpoints=n;
        assert(!panel_open(&p,NULL));
        result=4104;
        assert(!panel_send(&p,report) && method==3-n);
        result=4103;
        assert(panel_send(&p,report)==LIBUSB_ERROR_IO);
        result=LIBUSB_ERROR_NO_DEVICE;
        assert(panel_send(&p,report)==result);
        panel_close(&p);
        assert(!p.handle && !opened && !claimed);
    }
    puts("USB selection, interrupt/control, short write, disconnect and reopen passed");
}
