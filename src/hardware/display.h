/* 32x32 monochrome framebuffer. 4 bytes per row, bit 7 is the leftmost pixel. */
#ifndef Z8_DISPLAY_H
#define Z8_DISPLAY_H
#include <stdint.h>

#define Z8_FB_W 32
#define Z8_FB_H 32
#define Z8_FB_BYTES 128

enum { Z8_DISP_CLEAR = 0, Z8_DISP_INVERT = 1, Z8_DISP_FILL = 2 };

int z8_fb_get(const uint8_t *fb, int x, int y);
void z8_fb_set(uint8_t *fb, int x, int y, int on);
void z8_fb_command(uint8_t *fb, uint8_t cmd);
int z8_fb_count(const uint8_t *fb);
#endif
