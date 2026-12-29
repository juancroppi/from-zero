/* Interface to the x86-64 NASM routines in asm/ (Microsoft x64 ABI).
 *
 * Packed ALU results: bits 0-7 hold the 8-bit result, bits 8-15 hold the
 * ZERO-8 flag bits (Z, C, N, V) derived from the host CPU's own flags. */
#ifndef Z8_LOWLEVEL_H
#define Z8_LOWLEVEL_H
#include <stddef.h>
#include <stdint.h>

/* arithmetic.asm */
uint32_t z8_alu_add(uint32_t a, uint32_t b, uint32_t carry_in);
uint32_t z8_alu_sub(uint32_t a, uint32_t b, uint32_t borrow_in);
uint32_t z8_alu_mul(uint32_t a, uint32_t b); /* bits 0-15 = full product */

/* bit_operations.asm. Carry is the bit shifted or rotated out. */
uint32_t z8_bit_shl(uint32_t a);
uint32_t z8_bit_shr(uint32_t a);
uint32_t z8_bit_rol(uint32_t a);
uint32_t z8_bit_ror(uint32_t a);
uint32_t z8_bit_popcount(uint32_t a);

/* memory_operations.asm */
void z8_mem_fill(uint8_t *dst, uint32_t value, size_t count);
void z8_mem_copy(uint8_t *dst, const uint8_t *src, size_t count);
/* Returns the offset of the first match, or -1. */
int64_t z8_mem_find(const uint8_t *hay, size_t hay_len, const uint8_t *needle, size_t needle_len);
/* 16-bit Fletcher-style checksum over a byte range. */
uint32_t z8_mem_checksum(const uint8_t *data, size_t count);

#define Z8_ALU_VALUE(r) ((uint8_t)((r) & 0xFF))
#define Z8_ALU_FLAGS(r) ((uint8_t)(((r) >> 8) & 0xFF))
#endif
