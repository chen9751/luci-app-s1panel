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

int current(const char *json, size_t len, time_t now, struct reading *out)
{
    if (!len || len>16384 || memchr(json,0,len)) return 0;
    struct json_tokener *tok=json_tokener_new();
    if (!tok) return 0;
    json_tokener_set_flags(tok,JSON_TOKENER_STRICT);
    json_object *root=json_tokener_parse_ex(tok,json,(int)len);
    int ok=json_tokener_get_error(tok)==json_tokener_success &&
        json_tokener_get_parse_end(tok)==len;
    json_tokener_free(tok);
    if (!ok || !json_object_is_type(root,json_type_object)) goto bad;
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
    if (!isfinite(t) || t<=-99.5 || t>=99.5 || (d!=0 && d!=1) || k<0) goto bad;
    struct reading next={json_object_get_int64(timeval),now,k,d,(int)(t<0?t-0.5:t+0.5)};
    if (!fresh(&next,now)) goto bad;
    *out=next;
    json_object_put(root);
    return 1;
bad:
    json_object_put(root);
    return 0;
}
