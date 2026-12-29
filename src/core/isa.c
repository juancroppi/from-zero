#include "isa.h"
#include "i18n/i18n.h"
#include <ctype.h>
#include <stddef.h>

#define LEN_F_NONE 1
#define LEN_F_R 2
#define LEN_F_RR 2
#define LEN_F_RI 3
#define LEN_F_RBIT 3
#define LEN_F_RPORT 3
#define LEN_F_RM 4
#define LEN_F_MR 4
#define LEN_F_RX 4
#define LEN_F_XR 4
#define LEN_F_I 2
#define LEN_F_A 3

#define Z8_ROW(id, code, mn, form, cyc, cat, fl, beh, ex) \
    {OP_##id, code, mn, form, LEN_##form, cyc, cat, fl, beh, ex},
const Z8InsnDef z8_isa[OP_COUNT] = {Z8_ISA_LIST(Z8_ROW)};

static const Z8InsnDef *table[256];
static int table_ready;

const Z8InsnDef *z8_isa_lookup(uint8_t opcode) {
    if (!table_ready) {
        for (int i = 0; i < OP_COUNT; i++) table[z8_isa[i].opcode] = &z8_isa[i];
        table_ready = 1;
    }
    return table[opcode];
}

static int ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

int z8_isa_is_mnemonic(const char *name) {
    for (int i = 0; i < OP_COUNT; i++)
        if (ieq(z8_isa[i].mnemonic, name)) return 1;
    return 0;
}

int z8_form_length(Z8Form f) {
    static const int l[] = {1, 2, 2, 3, 3, 3, 4, 4, 4, 4, 2, 3};
    return l[f];
}

const char *z8_form_syntax(Z8Form f) {
    static const char *s[] = {"", "r", "dst, src", "r, imm8", "r, bit", "r[, port]",
                              "r, [addr]", "[addr], r", "r, [addr+x]", "[addr+x], r", "imm8", "addr"};
    return TR(s[f]);
}

const char *z8_form_encoding(Z8Form f) {
    static const char *s[] = {"op", "op rr", "op ds", "op rr ii", "op rr bb", "op rr pp",
                              "op rr lo hi", "op rr lo hi", "op rx lo hi", "op rx lo hi", "op ii", "op lo hi"};
    return s[f];
}

const char *z8_category_name(Z8Category c) {
    static const char *s[] = {"Data movement", "Arithmetic", "Logic", "Bit manipulation",
                              "Control flow", "Input / output", "System"};
    return TR(s[c]);
}

void z8_flags_mask_text(uint8_t mask, char *out) {
    static const char n[] = "ZCNVI";
    int k = 0;
    for (int i = 0; i < 5; i++)
        if (mask & (1 << i)) out[k++] = n[i];
    if (!k) out[k++] = '-';
    out[k] = 0;
}

Z8DecodeStatus z8_decode(const uint8_t *b, uint16_t addr, Z8Insn *o) {
    const Z8InsnDef *d = z8_isa_lookup(b[0]);
    o->def = d;
    o->addr = addr;
    o->reg = o->reg2 = 0;
    o->imm = 0;
    o->bytes[0] = b[0];
    if (!d) return DEC_BAD_OPCODE;
    for (int i = 1; i < d->length; i++) o->bytes[i] = b[i];
    switch (d->form) {
    case F_NONE: break;
    case F_R: o->reg = b[1]; break;
    case F_RR: o->reg = b[1] >> 4; o->reg2 = b[1] & 15; break;
    case F_RI: case F_RPORT: o->reg = b[1]; o->imm = b[2]; break;
    case F_RBIT:
        o->reg = b[1]; o->imm = b[2];
        if (b[2] > 7) return DEC_BAD_OPERAND;
        break;
    case F_RM: case F_MR: o->reg = b[1]; o->imm = (uint16_t)(b[2] | b[3] << 8); break;
    case F_RX: case F_XR:
        o->reg = b[1] >> 4; o->reg2 = b[1] & 15; o->imm = (uint16_t)(b[2] | b[3] << 8); break;
    case F_I: o->imm = b[1]; break;
    case F_A: o->imm = (uint16_t)(b[1] | b[2] << 8); break;
    }
    if (o->reg > 3 || o->reg2 > 3) return DEC_BAD_OPERAND;
    return DEC_OK;
}

int z8_encode(const Z8InsnDef *d, int r, int r2, uint16_t imm, uint8_t o[4]) {
    o[0] = d->opcode;
    switch (d->form) {
    case F_NONE: break;
    case F_R: o[1] = (uint8_t)r; break;
    case F_RR: o[1] = (uint8_t)(r << 4 | r2); break;
    case F_RI: case F_RBIT: case F_RPORT: o[1] = (uint8_t)r; o[2] = (uint8_t)imm; break;
    case F_RM: case F_MR: o[1] = (uint8_t)r; o[2] = imm & 0xFF; o[3] = imm >> 8; break;
    case F_RX: case F_XR: o[1] = (uint8_t)(r << 4 | r2); o[2] = imm & 0xFF; o[3] = imm >> 8; break;
    case F_I: o[1] = (uint8_t)imm; break;
    case F_A: o[1] = imm & 0xFF; o[2] = imm >> 8; break;
    }
    return d->length;
}
