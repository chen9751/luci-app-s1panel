#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc, char **argv)
{
    static uint16_t frame[S1_PIXELS];
    if (argc != 4) return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    s1_render(frame, atoi(argv[1]), atoi(argv[2]), atoi(argv[3]));
    for (int i = 0; i < S1_PIXELS; i++) {
        putchar(frame[i] & 255);
        putchar(frame[i] >> 8);
    }
    return fflush(stdout) || ferror(stdout);
}
