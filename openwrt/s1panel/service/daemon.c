// SPDX-License-Identifier: GPL-3.0-only
#define _POSIX_C_SOURCE 200809L
#include "usb.h"
#include "weather.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

static char timeout_arg[8];
static unsigned full_count,partial_count,recoveries;
static int demo,partial_failed;
static int option(const char *name,int def,int min,int max)
{
    const char *value=getenv(name);
    if (!value || !*value) return def;
    char *end;
    long n=strtol(value,&end,10);
    return *end || n<min || n>max ? def : (int)n;
}

static struct s1_layout saved=S1_DEFAULT_LAYOUT, trial=S1_DEFAULT_LAYOUT;
static const struct { int code,day,temp; } scenes[]={
    {0,0,0},{1,1,20},{0,1,28},{3,1,17},{63,1,12},{0,0,8},{73,1,-5}
};
static int preview_request(char *s)
{
    int a[10];
    for (int i=0;i<10;i++) {
        char *end;
        long n=strtol(s,&end,10);
        if (end==s || n < -100 || n>110 || *end!=(i==9?'\0':',')) return 0;
        a[i]=(int)n;
        s=end+1;
    }
    if (a[0]<1 || a[0]>6) return 0;
    if (a[1]<60 || a[1]>100) return 0;
    if (a[2]<-15 || a[2]>15) return 0;
    if (a[3]<-30 || a[3]>30) return 0;
    if (a[4]<70 || a[4]>110) return 0;
    if (a[5]<-15 || a[5]>15) return 0;
    if (a[6]<-30 || a[6]>30) return 0;
    if (a[7]<0 || a[7]>10) return 0;
    if (a[8]<50 || a[8]>100) return 0;
    if (a[9]<-10 || a[9]>10) return 0;
    trial=(struct s1_layout){a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9]};
    demo=a[0];
    return 2;
}
static int request(void)
{
    const char *path="/var/run/s1panel/request";
    FILE *f=fopen(path,"r");
    if (!f) return 0;
    char buf[128]={0};
    size_t n=fread(buf,1,sizeof(buf)-1,f);
    fclose(f);
    if (!n) return 0;
    unlink(path);
    buf[strcspn(buf,"\r\n")]=0;
    if (!strcmp(buf,"fetch")) return 1;
    if (!strcmp(buf,"demo")) { trial=saved; demo=1; return 2; }
    if (!strncmp(buf,"demo:",5)) return preview_request(buf+5);
    if (!strcmp(buf,"redraw")) return 3;
    return 0;
}

static volatile sig_atomic_t stop;
static uint16_t frame[S1_PIXELS], next[S1_PIXELS];
static void quit(int sig) { (void)sig; stop=1; }
static long long millis(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}

static pid_t fetch(FILE *file, char *url)
{
    pid_t pid=fork();
    if (!pid) {
        if (dup2(fileno(file),STDOUT_FILENO)<0) _exit(126);
        execl("/usr/bin/curl","curl","-q","--silent","--show-error","--fail",
              "--max-time",timeout_arg,"--max-filesize","16384","--proto","=https",
              "--write-out","\n%{http_code}",url,(char *)NULL);
        _exit(127);
    }
    return pid;
}

static const char *response(FILE *file, int status, struct reading *r)
{
    if (!WIFEXITED(status)) return "network";
    switch (WEXITSTATUS(status)) {
    case 0: break;
    case 22: return "http";
    case 28: return "timeout";
    case 60: return "certificate";
    default: return "network";
    }
    char data[16389];
    rewind(file);
    size_t n=fread(data,1,sizeof(data),file);
    if (n<5 || n==sizeof(data) || memcmp(data+n-4,"\n200",4)) return "http";
    data[n-4]=0;
    if (!current(data,n-4,time(NULL),r)) return weather_error();
    return "ok";
}

static void publish(const struct reading *r,const char *weather,const char *usb,int valid)
{
    FILE *fp=fopen("/var/run/s1panel/status.tmp","w");
    if (!fp) return;
    fprintf(fp,"{\"success\":%lld,\"sample\":%lld,\"weather\":\"%s\",\"usb\":\"%s\","
        "\"valid\":%d,\"temp\":%d,\"code\":%d,"
        "\"demo\":%d,\"full\":%u,\"partial\":%u,\"recoveries\":%u,\"fallback\":%d}\n",(long long)r->success,(long long)r->sample,
        weather,usb,valid,r->temp,r->code,demo,full_count,partial_count,recoveries,partial_failed);
    if (!fclose(fp)) rename("/var/run/s1panel/status.tmp","/var/run/s1panel/status.json");
}

int main(int argc,char **argv)
{
    char url[512];
    if (argc==2 && !strcmp(argv[1],"--check")) {
        char data[16385];
        size_t n=fread(data,1,sizeof(data),stdin);
        struct reading sample={0};
        if (ferror(stdin) || !current(data,n,time(NULL),&sample)) {
            fprintf(stderr,"Check failed: %s\n",ferror(stdin)?"read":weather_error());
            return 1;
        }
        printf("OK temp=%d code=%d day=%d sample=%lld\n",sample.temp,sample.code,sample.day,(long long)sample.sample);
        return 0;
    }
    int preview=argc==2 && !strcmp(argv[1],"--preview");
    if (!preview && (argc!=3 || !location(argv[1],argv[2],url,sizeof(url)))) return 2;
    signal(SIGINT,quit);
    signal(SIGTERM,quit);
    struct reading r={0};
    struct panel p={0};
    libusb_context *ctx=NULL;
    saved.icon_scale=option("S1_icon_scale",90,60,100);
    saved.icon_x=option("S1_icon_x",0,-15,15);
    saved.icon_y=option("S1_icon_y",16,-30,30);
    saved.temp_scale=option("S1_temp_scale",100,70,110);
    saved.temp_x=option("S1_temp_x",0,-15,15);
    saved.temp_y=option("S1_temp_y",-16,-30,30);
    saved.gap=option("S1_gap",4,0,10);
    saved.degree_scale=option("S1_degree_scale",70,50,100);
    saved.degree_y=option("S1_degree_y",0,-10,10);
    int period=option("S1_period",15,5,60);
    int timeout=option("S1_timeout",10,5,60);
    snprintf(timeout_arg,sizeof(timeout_arg),"%d",timeout);
    p.timeout_ms=option("S1_usb_timeout",2000,500,5000);
    int idle=option("S1_idle",S1_IDLE_MS,800,2000);
    int partial=option("S1_partial",1,0,1);
    long long due=0,retry=millis()+1000LL*option("S1_delay",getenv("S1_SERVICE")?1:0,0,10),beat=0,deadline=0;
    long long demo_end=0,poll_at=0;
    int initial=1,force=0,consecutive=0;
    unsigned failures=0,backoff=1;
    int valid=-1,changed=1,dirty=1;
    long long expires=0;
    const char *weather="pending", *usb="pending";
    FILE *file=NULL;
    pid_t child=0;
    if (preview) {
        expires=millis()+20000;
        r=(struct reading){time(NULL),time(NULL),1,1,20};
        fprintf(stderr,"20 second offline S1 display test: 20 C, partly cloudy\n");
    }
    while (!stop) {
        long long now=millis();
        if (preview && now>=expires) break;
        if (!preview && now>=poll_at) {
            poll_at=now+500;
            int cmd=request();
            if (cmd==1 && !child) { due=0; weather="pending"; changed=1; }
            if (cmd==2) { demo_end=now+20000; changed=1; }
            if (cmd==3) { force=dirty=1; demo=0; changed=1; }
        }
        if (demo && now>=demo_end) { demo=0; changed=1; }
        if (!preview && !child && now>=due) {
            file=tmpfile();
            child=file?fetch(file,url):-1;
            deadline=now+1000LL*(timeout+1);
        }
        if (child) {
            int status=0;
            if (child>0 && now>=deadline) kill(child,SIGKILL);
            pid_t done=child>0?waitpid(child,&status,WNOHANG):-1;
            if (done>0 || (done<0 && (child<0 || errno!=EINTR))) {
                weather=done>0?response(file,status,&r):"network";
                if (file) fclose(file);
                file=NULL;
                child=0;
                if (!strcmp(weather,"ok")) {
                    failures=0;
                    expires=now+3600000;
                    if (!s1_icon(r.code,r.day)) fprintf(stderr,"Unknown weather code %d\n",r.code);
                } else {
                    if (failures<3) failures++;
                    fprintf(stderr,"Weather: %s\n",weather);
                }
                due=now+(failures ? 1000LL*interval(failures) : 60000LL*period);
                changed=1;
            }
        }
        int good=preview || (now<expires && fresh(&r,time(NULL)));
        if (!good && valid==1) expires=0;
        if (changed || good!=valid) {
            valid=good;
            if (demo) s1_draw(next,scenes[demo].code,scenes[demo].day,scenes[demo].temp,&trial);
            else s1_draw(next,r.code,r.day,valid?r.temp:S1_MISSING,&saved);
            dirty=initial || force || memcmp(next,frame,sizeof(frame))!=0;
            changed=1;
        }
        int rc=0;
        if (!p.handle && now>=retry) {
            rc=libusb_init(&ctx);
            if (!rc) rc=panel_open(&p,ctx);
            initial=dirty=1;
        }
        if (p.handle && (dirty || now>=beat)) {
            if (dirty) {
                int delta=!initial && !force && partial && !partial_failed;
                if (initial) rc=s1_start(panel_send,&p,next);
                else if (delta) rc=s1_update(panel_send,&p,frame,next);
                else rc=s1_redraw(panel_send,&p,next);
                if (rc && delta) {
                    partial_failed=1;
                    fprintf(stderr,"LCD: partial update failed, switching to full redraw until restart\n");
                }
                if (!rc) {
                    memcpy(frame,next,sizeof(frame));
                    if (delta) partial_count++; else full_count++;
                    initial=dirty=force=0;
                    if (consecutive) {
                        recoveries++;
                        fprintf(stderr,"LCD: recovered after %d failed attempts\n",consecutive);
                        consecutive=0;
                    }
                    backoff=1;
                    usb="ok";
                    changed=1;
                }
            } else {
                time_t t=time(NULL);
                struct tm local;
                rc=localtime_r(&t,&local)?s1_heartbeat(panel_send,&p,&local):LIBUSB_ERROR_OTHER;
            }
            beat=millis()+idle;
        }
        if (rc) {
            panel_close(&p);
            if (ctx) libusb_exit(ctx);
            ctx=NULL;
            consecutive++;
            usb=libusb_error_name(rc);
            if (consecutive==1 || consecutive==3 || consecutive%20==0)
                fprintf(stderr,"LCD: %s (%s, retry in %u s)\n",usb,
                    initial?"initial frame":dirty?"update":"heartbeat",backoff);
            retry=millis()+backoff*1000;
            if (backoff<16) backoff*=2;
            changed=1;
        }
        if (changed) { if (!preview) publish(&r,weather,usb,valid); changed=0; }
        struct timespec pause={0,100000000};
        nanosleep(&pause,NULL);
    }
    if (child>0) { kill(child,SIGKILL); waitpid(child,NULL,0); }
    if (file) fclose(file);
    if (p.handle) { memset(frame,0,sizeof(frame)); s1_redraw(panel_send,&p,frame); }
    panel_close(&p);
    if (ctx) libusb_exit(ctx);
    if (!preview) publish(&r,"stopped","stopped",0);
    return preview && strcmp(usb,"ok") ? 1 : 0;
}
