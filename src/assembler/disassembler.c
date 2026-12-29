#include "i18n/i18n.h"
#include "disassembler.h"
#include "core/registers.h"
#include "hardware/io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void addr_text(uint16_t a, const Z8Program *s, char *o, size_t n) {
    const char *l = z8_label_at(s, a);
    if (l) snprintf(o, n, "%s", l); else snprintf(o, n, "0x%04X", a);
}

void z8_format_insn(const Z8Insn *in, const Z8Program *s, char *o, size_t n) {
    if (!in->def) { snprintf(o, n, ".db 0x%02X", in->bytes[0]); return; }
    const char *m = in->def->mnemonic, *r = z8_reg_name(in->reg), *x = z8_reg_name(in->reg2);
    char a[72];
    switch (in->def->form) {
    case F_NONE: snprintf(o, n, "%s", m); break;
    case F_R: snprintf(o, n, "%s %s", m, r); break;
    case F_RR: snprintf(o, n, "%s %s, %s", m, r, x); break;
    case F_RI: snprintf(o, n, "%s %s, 0x%02X", m, r, in->imm); break;
    case F_RBIT: snprintf(o, n, "%s %s, %u", m, r, in->imm); break;
    case F_RPORT:
        if (z8_io_valid(in->imm)) snprintf(o, n, "%s %s, %s", m, r, z8_ports[in->imm].name);
        else snprintf(o, n, "%s %s, %u", m, r, in->imm);
        break;
    case F_RM: addr_text(in->imm, s, a, sizeof a); snprintf(o, n, "%s %s, [%s]", m, r, a); break;
    case F_MR: addr_text(in->imm, s, a, sizeof a); snprintf(o, n, "%s [%s], %s", m, a, r); break;
    case F_RX: case F_XR: {
        const char *prev = in->imm ? z8_label_at(s, (uint16_t)(in->imm - 1)) : NULL;
        if (prev && !z8_label_at(s, in->imm)) snprintf(a, sizeof a, "%s+1", prev);
        else addr_text(in->imm, s, a, sizeof a);
        if (in->def->form == F_RX) snprintf(o, n, "%s %s, [%s+%s]", m, r, a, x);
        else snprintf(o, n, "%s [%s+%s], %s", m, a, x, r);
        break;
    }
    case F_I: snprintf(o, n, "%s %u", m, in->imm); break;
    case F_A: addr_text(in->imm, s, a, sizeof a); snprintf(o, n, "%s %s", m, a); break;
    }
}

int z8_disasm(const uint8_t *mem, uint16_t addr, const Z8Program *s, char *o, size_t n) {
    uint8_t b[4] = {0};
    for (int i = 0; i < 4 && addr + i < 0x10000; i++) b[i] = mem[addr + i];
    Z8Insn in;
    if (z8_decode(b, addr, &in) != DEC_OK || addr + in.def->length > 0x10000) {
        snprintf(o, n, ".db 0x%02X", b[0]);
        return 1;
    }
    z8_format_insn(&in, s, o, n);
    return in.def->length;
}

void z8_format_bytes(const uint8_t *b, int n, char *o, size_t cap) {
    size_t k = 0;
    if (cap) o[0] = 0;
    for (int i = 0; i < n && k + 4 <= cap; i++) k += (size_t)snprintf(o + k, cap - k, i ? " %02X" : "%02X", b[i]);
}

char *z8_disasm_program(const Z8Program *p) {
    size_t cap = 256 + (size_t)(p->code_bytes + p->data_bytes) * 48;
    char *out = malloc(cap);
    if (!out) return NULL;
    size_t k = (size_t)snprintf(out, cap, TR("; Disassembled machine code\n    .entry 0x%04X\n"), p->entry);
    int expect = -1;
    for (int a = p->low; a <= p->high;) {
        if (!p->map[a]) { a++; continue; }
        if (a != expect) k += (size_t)snprintf(out + k, cap - k, "    .org 0x%04X\n", a);
        char t[96]; int len = 1;
        if (p->map[a] == MAP_CODE_START) len = z8_disasm(p->image, (uint16_t)a, NULL, t, sizeof t);
        else snprintf(t, sizeof t, ".db 0x%02X", p->image[a]);
        k += (size_t)snprintf(out + k, cap - k, "    %-20s ; %04X\n", t, a);
        a += len; expect = a;
    }
    return out;
}
