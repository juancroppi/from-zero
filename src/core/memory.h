#ifndef Z8_MEMORY_H
#define Z8_MEMORY_H
#include <stdint.h>

#define Z8_MEM_SIZE 0x10000
#define Z8_RAM_BASE 0x0000
#define Z8_STACK_BASE 0x7C00
#define Z8_STACK_TOP 0x8000 /* SP when the stack is empty */
#define Z8_PROGRAM_BASE 0x8000
#define Z8_EXPANSION_BASE 0xC000
#define Z8_RESERVED_BASE 0xD000
#define Z8_FB_BASE 0xF000
#define Z8_MMIO_BASE 0xF080
#define Z8_ROM_BASE 0xFF00

typedef enum { REG_RAM, REG_STACK, REG_PROGRAM, REG_EXPANSION, REG_RESERVED, REG_FB, REG_MMIO, REG_ROM, REG_COUNT } Z8RegionId;

enum { PERM_R = 1, PERM_W = 2, PERM_X = 4 };

typedef struct {
    Z8RegionId id;
    const char *name;
    uint32_t start, end; /* inclusive */
    int perms;
} Z8Region;

typedef struct {
    uint8_t data[Z8_MEM_SIZE];
    uint32_t stamp[Z8_MEM_SIZE]; /* write generation of each byte, for highlighting */
    uint32_t generation;
} Z8Memory;

extern const Z8Region z8_regions[];
extern const int z8_region_count;
const Z8Region *z8_region_at(uint16_t addr);
int z8_mem_perms(uint32_t addr);

void z8_mem_reset(Z8Memory *m);
void z8_mem_poke(Z8Memory *m, uint16_t addr, uint8_t v); /* raw write, records stamp */
void z8_mem_load(Z8Memory *m, uint16_t addr, const uint8_t *src, int len);
#endif
