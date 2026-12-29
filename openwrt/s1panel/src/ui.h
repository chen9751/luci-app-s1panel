#ifndef S1_UI_H
#define S1_UI_H
#include <stdint.h>
#define S1_WIDTH 170
#define S1_HEIGHT 320
#define S1_PIXELS (S1_WIDTH * S1_HEIGHT)
#define S1_MISSING 127
/* Caller supplies a logical portrait framebuffer. Temperature is rounded Celsius. */
struct s1_layout { int icon_scale, icon_x, icon_y, temp_scale, temp_x, temp_y, gap, degree_scale, degree_y; };
#define S1_DEFAULT_LAYOUT {90,0,16,100,0,-16,4,70,0}
void s1_draw(uint16_t frame[S1_PIXELS], int code, int day, int temp, const struct s1_layout *layout);
void s1_render(uint16_t frame[S1_PIXELS], int code, int day, int temp);
int s1_icon(int code, int day);
#endif
