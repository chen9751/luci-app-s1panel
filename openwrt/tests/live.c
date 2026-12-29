#include "weather.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    (void)argv;
    if (argc==2) {
        char url[512];
        if (!location("25.04","102.71",url,sizeof(url))) return 1;
        puts(url);
        return 0;
    }
    char json[16385];
    struct reading r;
    size_t n=fread(json,1,sizeof(json),stdin);
    if (!current(json,n,time(NULL),&r)) return 1;
    printf("Live response parsed: code %d day %d temperature %d\n",r.code,r.day,r.temp);
    return 0;
}
