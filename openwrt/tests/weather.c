#include "weather.h"
#ifdef SDK_JSON_C_018
#include <json-c/json.h>
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define NOW 1800000000
#define SAMPLE(t,d,k,s) "{\"current\":{\"temperature_2m\":" #t ",\"is_day\":" #d ",\"weather_code\":" #k ",\"time\":" #s "}}"
#define TEST(s) current(s,strlen(s),NOW,&r)
int main(void)
{
    char url[512];
    assert(location("-90","180",url,sizeof(url)));
    assert(!location("91","0",url,sizeof(url)));
    assert(!location("1x","1",url,sizeof(url)));
    assert(!location("0","181",url,sizeof(url)));
    assert(interval(0)==900 && interval(1)==60 && interval(2)==300 && interval(3)==900);
    struct reading r={0};
    const char real[]="{\"latitude\":25.06151,\"longitude\":102.70474,\"generationtime_ms\":0.08106231689453125,\"utc_offset_seconds\":0,\"timezone\":\"GMT\",\"timezone_abbreviation\":\"GMT\",\"elevation\":1902.0,\"current_units\":{\"time\":\"unixtime\",\"interval\":\"seconds\",\"temperature_2m\":\"°C\",\"weather_code\":\"wmo code\",\"is_day\":\"\"},\"current\":{\"time\":1798535700,\"interval\":900,\"temperature_2m\":20.2,\"weather_code\":2,\"is_day\":1}}";
    assert(strlen(real)==385 && (unsigned char)real[246]==0xc2);
#ifdef SDK_JSON_C_018
    struct json_tokener *tok=json_tokener_new();
    assert(tok);
    json_tokener_set_flags(tok,JSON_TOKENER_STRICT);
    json_object *raw=json_tokener_parse_ex(tok,real,(int)strlen(real));
    printf("Unmodified json-c 0.18: %s at %zu/%zu bytes\n",
        json_tokener_error_desc(json_tokener_get_error(tok)),json_tokener_get_parse_end(tok),strlen(real));
    json_object_put(raw);
    json_tokener_free(tok);
#endif
    assert(current(real,strlen(real),1798536132,&r));
    assert(r.temp==20 && r.day==1 && r.code==2);
    printf("S1 Kunming response passed: temp=%d code=%d day=%d\n",r.temp,r.code,r.day);
    assert(!TEST("{\"bad\":\"°\x01\"}"));
    assert(!current(real,strlen(real),1798539300,&r) && !strcmp(weather_error(),"expired"));
    assert(!current(real,strlen(real),1798535399,&r) && !strcmp(weather_error(),"future"));
    assert(TEST("\xef\xbb\xbf" SAMPLE(20.2,1,2,1800000000) "\r\n"));
    assert(TEST(SAMPLE(0,0,0,1800000000)) && !r.temp && !r.day);
    assert(TEST(SAMPLE(-0.4,1,3,1800000000)) && !r.temp);
    assert(TEST(SAMPLE(3.5,1,3,1800000000)) && r.temp==4);
    assert(TEST(SAMPLE(-4.5,1,123,1800000000)) && r.temp==-5 && r.code==123);
    assert(!TEST(SAMPLE(0,2,0,1800000000)));
    assert(!TEST(SAMPLE("2",1,0,1800000000)));
    assert(!TEST(SAMPLE(2,1,null,1800000000)));
    assert(!TEST(SAMPLE(2,1,0,1799996400)));
    assert(!TEST(SAMPLE(2,1,0,1800000301)));
    assert(!TEST("{") && !TEST("{}") && !TEST(SAMPLE(1,1,0,1800000000) "bad"));
    assert(r.temp==-5 && fresh(&r,NOW+3599) && !fresh(&r,NOW+3600));
    assert(!fresh(&r,0));
    puts("Weather data, rounding, expiry, invalid responses and retry intervals passed");
}
