#include "ui.h"
#include <assert.h>
#include <stdio.h>
static uint16_t pixels[S1_PIXELS];
int main(void)
{
    const struct s1_layout layouts[]={
        S1_DEFAULT_LAYOUT,{60,-15,-30,70,-15,30,0,50,10},
        {100,15,30,110,15,-30,10,100,-10},{100,-15,-30,110,-15,30,0,50,10}
    };
    for (unsigned i=0;i<sizeof(layouts)/sizeof(layouts[0]);i++)
        for (int t=-99;t<=99;t++) {
            s1_draw(pixels,(t+99)%100,(t+99)/100,t,&layouts[i]);
            int found=0;
            for (int y=0;y<320;y++) for (int x=0;x<170;x++) {
                if (!pixels[170*y+x]) continue;
                assert(x>=6 && x<164 && y>=4 && y<316 && (y<156 || y>=164));
                if (y>=164) found=1;
            }
            assert(found);
        }
    puts("Layout bounds passed for 796 combinations");
}
