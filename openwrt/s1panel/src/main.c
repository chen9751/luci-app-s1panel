// SPDX-License-Identifier: GPL-3.0-only
#define _POSIX_C_SOURCE 200809L
#include "usb.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile sig_atomic_t stop;
static uint16_t frame[S1_PIXELS];
static void on_signal(int sig) { (void)sig; stop=1; }

static void wait_ms(unsigned ms)
{
    struct timespec t={ms/1000,(ms%1000)*1000000L};
    while (!stop && nanosleep(&t,&t) && errno==EINTR) {}
}

static int number(const char *s, int lo, int hi)
{
    char *end;
    long n=strtol(s,&end,10);
    if (end==s || *end || n<lo || n>hi) {
        fprintf(stderr,"Invalid argument: %s\n",s);
        exit(2);
    }
    return (int)n;
}

static int prepare(int argc,char **argv)
{
    if (argc==5 && !strcmp(argv[1],"weather")) {
        s1_render(frame,number(argv[2],0,255),number(argv[3],0,1),number(argv[4],-99,99));
        return 0;
    }
    if (argc!=2) return -1;
    const char *patterns[]={"red","green","blue","black","corners"};
    const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff};
    for (int i=0;i<5;i++) {
        if (strcmp(argv[1],patterns[i])) continue;
        for (int y=0;y<S1_HEIGHT;y++) for (int x=0;x<S1_WIDTH;x++) {
            int edge=(x<36 || x>=S1_WIDTH-36) && (y<36 || y>=S1_HEIGHT-36);
            frame[y*S1_WIDTH+x]=i<3 ? colors[i] :
                (i==4 && edge ? colors[(y>=160)*2+(x>=85)] : 0);
        }
        return 0;
    }
    return -1;
}

static int session(unsigned *delay)
{
    libusb_context *ctx=NULL;
    struct panel p={0};
    int rc=libusb_init(&ctx);
    if (rc) return rc;
    rc=panel_open(&p,ctx);
    if (!rc) {
        fprintf(stderr,"04d9:fd01 interface 1, %s OUT 0x%02x\n",p.out?"interrupt":"control",p.out);
        rc=s1_start(panel_send,&p,frame);
    }
    if (!rc) *delay=1;
    if (!rc) fprintf(stderr,"Frame sent; idle heartbeat every %d ms\n",S1_IDLE_MS);
    while (!rc && !stop) {
        wait_ms(S1_IDLE_MS);
        if (stop) break;
        time_t t=time(NULL);
        struct tm local;
        if (!localtime_r(&t,&local)) {rc=LIBUSB_ERROR_OTHER; break;}
        rc=s1_heartbeat(panel_send,&p,&local);
    }
    panel_close(&p);
    libusb_exit(ctx);
    return rc;
}

int main(int argc,char **argv)
{
    if (prepare(argc,argv)) {
        fprintf(stderr,"Usage: %s red|green|blue|black|corners|weather CODE DAY TEMP\n",argv[0]);
        return 2;
    }
    signal(SIGINT,on_signal);
    signal(SIGTERM,on_signal);
    unsigned delay=1;
    while (!stop) {
        int rc=session(&delay);
        if (!rc || stop) break;
        fprintf(stderr,"LCD: %s; retry in %us\n",libusb_error_name(rc),delay);
        wait_ms(delay*1000);
        if (delay<16) delay*=2;
    }
    return 0;
}
