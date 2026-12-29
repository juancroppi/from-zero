#include "memory.h"
#include "lowlevel.h"
#include "hardware/io.h"
#include <string.h>

const Z8Region z8_regions[] = {
    {REG_RAM, "General RAM", 0x0000, 0x7BFF, PERM_R | PERM_W | PERM_X},
    {REG_STACK, "Stack", 0x7C00, 0x7FFF, PERM_R | PERM_W | PERM_X},
    {REG_PROGRAM, "Program", 0x8000, 0xBFFF, PERM_R | PERM_W | PERM_X},
    {REG_EXPANSION, "Expansion RAM", 0xC000, 0xCFFF, PERM_R | PERM_W | PERM_X},
    {REG_RESERVED, "Reserved", 0xD000, 0xEFFF, 0},
    {REG_FB, "Framebuffer", 0xF000, 0xF07F, PERM_R | PERM_W},
    {REG_MMIO, "I/O registers", 0xF080, 0xF080 + PORT_COUNT - 1, PERM_R | PERM_W},
    {REG_RESERVED, "Reserved", 0xF080 + PORT_COUNT, 0xFEFF, 0},
    {REG_ROM, "System ROM", 0xFF00, 0xFFFF, PERM_R},
};
const int z8_region_count = sizeof z8_regions / sizeof z8_regions[0];

const Z8Region *z8_region_at(uint16_t a) {
    for (int i = 0; i < z8_region_count; i++)
        if (a <= z8_regions[i].end) return &z8_regions[i];
    return &z8_regions[z8_region_count - 1];
}

int z8_mem_perms(uint32_t a) {
    if (a < Z8_RESERVED_BASE) return PERM_R | PERM_W | PERM_X;
    if (a > 0xFFFF) return 0;
    return z8_region_at((uint16_t)a)->perms;
}

void z8_mem_reset(Z8Memory *m) {
    static const char id[] = "ZERO-8 SYSTEM ROM v1.0 - FROM ZERO";
    z8_mem_fill(m->data, 0, Z8_MEM_SIZE);
    memset(m->stamp, 0, sizeof m->stamp);
    m->generation = 0;
    z8_mem_copy(m->data + Z8_ROM_BASE, (const uint8_t *)id, sizeof id);
    /* 0xFF40: bit masks 0..7, 0xFF48: masks 7..0, 0xFF50: hex digits. */
    for (int i = 0; i < 8; i++) {
        m->data[0xFF40 + i] = (uint8_t)(1 << i);
        m->data[0xFF48 + i] = (uint8_t)(0x80 >> i);
    }
    z8_mem_copy(m->data + 0xFF50, (const uint8_t *)"0123456789ABCDEF", 16);
}

void z8_mem_poke(Z8Memory *m, uint16_t addr, uint8_t v) {
    m->data[addr] = v;
    m->stamp[addr] = ++m->generation;
}

void z8_mem_load(Z8Memory *m, uint16_t addr, const uint8_t *src, int len) {
    if (len <= 0) return;
    if (addr + len > Z8_MEM_SIZE) len = Z8_MEM_SIZE - addr;
    z8_mem_copy(m->data + addr, src, (size_t)len);
}
