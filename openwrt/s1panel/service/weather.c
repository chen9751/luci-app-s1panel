// SPDX-License-Identifier: GPL-3.0-only
#include "weather.h"
#include <json-c/json.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int coordinate(const char *s, int bound, double *v)
{
    char *end;
    if (!*s || strspn(s,"0123456789-.")!=strlen(s)) return 0;
    *v=strtod(s,&end);
    return !*end && isfinite(*v) && *v>=-bound && *v<=bound;
}

int location(const char *lat, const char *lon, char *url, size_t size)
{
    double x,y;
    if (!coordinate(lat,90,&x) || !coordinate(lon,180,&y)) return 0;
    int n=snprintf(url,size,"https://api.open-meteo.com/v1/forecast?latitude=%.6f&longitude=%.6f"
        "&current=temperature_2m,weather_code,is_day&temperature_unit=celsius&timeformat=unixtime&timezone=UTC",x,y);
    return n>0 && (size_t)n<size;
}

int fresh(const struct reading *r, time_t now)
{
    return now>=1704067200 && r->sample>now-3600 && r->sample<=now+300 &&
        r->success<=now && now-r->success<3600;
}

unsigned interval(unsigned failures)
{
    return failures==1 ? 60 : failures==2 ? 300 : 900;
}

static const char *reason;
const char *weather_error(void) { return reason; }

// json-c 0.18 strict mode compares a signed char with 0x1f on x86.
// Encode the UTF-8 degree sign in Open-Meteo units as the equivalent
// JSON escape. All other bytes and strict validation remain unchanged.
static char *escape_degrees(const char *src, size_t n, size_t *outlen)
{
    char *dst=malloc(3*n+1);
    if (!dst) return NULL;
    size_t j=0;
    for (size_t i=0;i<n;i++) {
        if (i+1<n && (unsigned char)src[i]==0xc2 && (unsigned char)src[i+1]==0xb0) {
            memcpy(dst+j,"\\u00b0",6);
            j+=6;
            i++;
        } else dst[j++]=src[i];
    }
    dst[j]=0;
    *outlen=j;
    return dst;
}

int current(const char *json, size_t len, time_t now, struct reading *out)
{
    reason="invalid";
    if (!len || len>16384 || memchr(json,0,len)) return 0;
    if (len>=3 && !memcmp(json,"\xef\xbb\xbf",3)) { json+=3; len-=3; }
    while (len && strchr(" \r\n\t",json[len-1])) --len;
    if (!len) return 0;
    struct json_tokener *tok=json_tokener_new();
    if (!tok) return 0;
    json_tokener_set_flags(tok,JSON_TOKENER_STRICT);
    char *escaped=escape_degrees(json,len,&len);
    if (!escaped) { json_tokener_free(tok); return 0; }
    json_object *root=json_tokener_parse_ex(tok,escaped,(int)len);
    free(escaped);
    int ok=json_tokener_get_error(tok)==json_tokener_success &&
        json_tokener_get_parse_end(tok)==len;
    if (!ok) fprintf(stderr,"Weather JSON: %s at %zu/%zu bytes\n",
        json_tokener_error_desc(json_tokener_get_error(tok)),json_tokener_get_parse_end(tok),len);
    json_tokener_free(tok);
    if (!ok || !json_object_is_type(root,json_type_object)) goto bad;
    reason="fields";
    json_object *c=json_object_object_get(root,"current");
    if (!json_object_is_type(c,json_type_object)) goto bad;
    json_object *timeval=json_object_object_get(c,"time");
    json_object *temp=json_object_object_get(c,"temperature_2m");
    json_object *day=json_object_object_get(c,"is_day");
    json_object *code=json_object_object_get(c,"weather_code");
    if (!json_object_is_type(timeval,json_type_int) || !json_object_is_type(day,json_type_int) ||
        !json_object_is_type(code,json_type_int) || !(json_object_is_type(temp,json_type_double) ||
        json_object_is_type(temp,json_type_int))) goto bad;
    double t=json_object_get_double(temp);
    int d=json_object_get_int(day), k=json_object_get_int(code);
    reason="range";
    if (!isfinite(t) || t<=-99.5 || t>=99.5 || (d!=0 && d!=1) || k<0) goto bad;
    struct reading next={json_object_get_int64(timeval),now,k,d,(int)(t<0?t-0.5:t+0.5)};
    if (!fresh(&next,now)) {
        reason=next.sample>now+300 ? "future" : "expired";
        fprintf(stderr,"Weather time: sample=%lld now=%lld\n",(long long)next.sample,(long long)now);
        goto bad;
    }
    reason="ok";
    *out=next;
    json_object_put(root);
    return 1;
bad:
    fprintf(stderr,"Weather validation: %s (%zu bytes)\n",reason,len);
    json_object_put(root);
    return 0;
}
