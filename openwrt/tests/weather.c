#include "weather.h"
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
