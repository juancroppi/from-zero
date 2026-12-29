#include "flags.h"
#include "i18n/i18n.h"

uint8_t z8_flags_zn(uint8_t v) {
    return (uint8_t)((v == 0 ? Z8_FLAG_Z : 0) | ((v & 0x80) ? Z8_FLAG_N : 0));
}

uint8_t z8_flags_merge(uint8_t flags, uint8_t mask, uint8_t value) {
    return (uint8_t)(((flags & ~mask) | (value & mask)) & Z8_FLAGS_ALL);
}

void z8_flags_format(uint8_t flags, char out[6]) {
    static const char names[] = "ZCNVI";
    for (int i = 0; i < 5; i++)
        out[i] = (flags >> i) & 1 ? names[i] : (char)(names[i] + 32);
    out[5] = 0;
}

const char *z8_flag_name(int bit) {
    static const char *n[] = {"ZERO", "CARRY", "NEGATIVE", "OVERFLOW", "INTERRUPT"};
    return (bit >= 0 && bit < 5) ? n[bit] : "?";
}

const char *z8_flag_help(int bit) {
    static const char *h[] = {
        "ZERO: set when the result of the last operation was 0. Tested by JZ and JNZ.",
        "CARRY: set on unsigned overflow, on a borrow in subtraction, or by the bit shifted out. Tested by JC and JNC.",
        "NEGATIVE: copies bit 7 of the result, the sign bit of a signed number. Tested by JN and JP.",
        "OVERFLOW: set when a signed result does not fit in -128..127, or a product exceeds 255.",
        "INTERRUPT ENABLE: when set, the timer interrupt may interrupt the program. Controlled by EI and DI."};
    return (bit >= 0 && bit < 5) ? TR(h[bit]) : "";
}
