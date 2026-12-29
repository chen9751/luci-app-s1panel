// SPDX-License-Identifier: GPL-3.0-only
#ifndef S1_WEATHER_H
#define S1_WEATHER_H
#include <time.h>
#include <stddef.h>
struct reading { time_t sample, success; int code, day, temp; };
int location(const char *lat, const char *lon, char *url, size_t size);
const char *weather_error(void);
int current(const char *json, size_t len, time_t now, struct reading *out);
int fresh(const struct reading *r, time_t now);
unsigned interval(unsigned failures);
#endif
