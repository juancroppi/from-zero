#include "display.h"
#include "core/lowlevel.h"

int z8_fb_get(const uint8_t *fb, int x, int y) {
    x &= 31; y &= 31;
    return (fb[y * 4 + (x >> 3)] >> (7 - (x & 7))) & 1;
}

void z8_fb_set(uint8_t *fb, int x, int y, int on) {
    x &= 31; y &= 31;
    uint8_t m = (uint8_t)(0x80 >> (x & 7));
    if (on) fb[y * 4 + (x >> 3)] |= m;
    else fb[y * 4 + (x >> 3)] &= (uint8_t)~m;
}

void z8_fb_command(uint8_t *fb, uint8_t cmd) {
    switch (cmd) {
    case Z8_DISP_CLEAR: z8_mem_fill(fb, 0x00, Z8_FB_BYTES); break;
    case Z8_DISP_INVERT: for (int i = 0; i < Z8_FB_BYTES; i++) fb[i] ^= 0xFF; break;
    case Z8_DISP_FILL: z8_mem_fill(fb, 0xFF, Z8_FB_BYTES); break;
    default: break;
    }
}

int z8_fb_count(const uint8_t *fb) {
    int n = 0;
    for (int i = 0; i < Z8_FB_BYTES; i++) n += (int)z8_bit_popcount(fb[i]);
    return n;
}
