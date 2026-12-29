#ifndef Z8_FLAGS_H
#define Z8_FLAGS_H
#include <stdint.h>

enum {
    Z8_FLAG_Z = 0x01,
    Z8_FLAG_C = 0x02,
    Z8_FLAG_N = 0x04,
    Z8_FLAG_V = 0x08,
    Z8_FLAG_I = 0x10,
    Z8_FLAGS_ARITH = 0x0F,
    Z8_FLAGS_ALL = 0x1F
};

/* Z and N bits for an 8-bit result. */
uint8_t z8_flags_zn(uint8_t value);
/* Replace the bits in `mask` of `flags` with those from `value`. */
uint8_t z8_flags_merge(uint8_t flags, uint8_t mask, uint8_t value);
/* Writes e.g. "ZcNvi" (uppercase = set). Buffer must hold 6 bytes. */
void z8_flags_format(uint8_t flags, char out[6]);
const char *z8_flag_name(int bit);
const char *z8_flag_help(int bit);
#endif
