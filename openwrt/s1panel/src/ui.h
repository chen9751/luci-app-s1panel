#ifndef S1_UI_H
#define S1_UI_H
#include <stdint.h>
#define S1_WIDTH 170
#define S1_HEIGHT 320
#define S1_PIXELS (S1_WIDTH * S1_HEIGHT)
#define S1_MISSING 127
/* Caller supplies a logical portrait framebuffer. Temperature is rounded Celsius. */
void s1_render(uint16_t frame[S1_PIXELS], int code, int day, int temp);
int s1_icon(int code, int day);
#endif
