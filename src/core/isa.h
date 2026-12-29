/* Authoritative ZERO-8 instruction set definition. */
#ifndef Z8_ISA_H
#define Z8_ISA_H
#include <stdint.h>
#include "flags.h"

typedef enum {
    F_NONE,  /* op                      */
    F_R,     /* op, r                   : OP r        */
    F_RR,    /* op, (d<<4)|s            : OP d, s     */
    F_RI,    /* op, r, imm8             : OP r, imm   */
    F_RBIT,  /* op, r, bit (0-7)        : OP r, n     */
    F_RPORT, /* op, r, port             : OP r[, port]*/
    F_RM,    /* op, r, lo, hi           : OP r, [m]   */
    F_MR,    /* op, r, lo, hi           : OP [m], r   */
    F_RX,    /* op, (r<<4)|x, lo, hi    : OP r, [m+x] */
    F_XR,    /* op, (r<<4)|x, lo, hi    : OP [m+x], r */
    F_I,     /* op, imm8                : OP imm      */
    F_A      /* op, lo, hi              : OP addr     */
} Z8Form;

typedef enum { CAT_DATA, CAT_ARITH, CAT_LOGIC, CAT_BIT, CAT_FLOW, CAT_IO, CAT_SYS, CAT_COUNT } Z8Category;

#define FA Z8_FLAGS_ARITH
#define FZN (Z8_FLAG_Z | Z8_FLAG_N | Z8_FLAG_V)
#define FZCN (Z8_FLAG_Z | Z8_FLAG_C | Z8_FLAG_N)

/* X(id, opcode, mnemonic, form, cycles, category, flags, behavior, example) */
#define Z8_ISA_LIST(X) \
X(NOP,   0x00, "NOP",   F_NONE, 1, CAT_DATA, 0, "Does nothing for one cycle.", "NOP") \
X(MOV,   0x01, "MOV",   F_RR,   1, CAT_DATA, 0, "Copies the source register into the destination register.", "MOV B, A") \
X(LDI,   0x02, "LDI",   F_RI,   2, CAT_DATA, 0, "Loads an 8-bit immediate value into a register.", "LDI A, 42") \
X(LDM,   0x03, "LDM",   F_RM,   4, CAT_DATA, 0, "Loads the byte at a memory address into a register.", "LDM A, [score]") \
X(LDMX,  0x04, "LDM",   F_RX,   5, CAT_DATA, 0, "Loads the byte at base address plus index register.", "LDM A, [table+B]") \
X(STM,   0x05, "STM",   F_MR,   4, CAT_DATA, 0, "Stores a register into a memory address.", "STM [score], A") \
X(STMX,  0x06, "STM",   F_XR,   5, CAT_DATA, 0, "Stores a register at base address plus index register.", "STM [table+B], A") \
X(PUSH,  0x07, "PUSH",  F_R,    3, CAT_DATA, 0, "Decrements SP and writes the register onto the stack.", "PUSH A") \
X(POP,   0x08, "POP",   F_R,    3, CAT_DATA, 0, "Reads the top of the stack into a register and increments SP.", "POP B") \
X(XCHG,  0x09, "XCHG",  F_RR,   2, CAT_DATA, 0, "Swaps the contents of two registers.", "XCHG A, B") \
X(ADD,   0x10, "ADD",   F_RR,   1, CAT_ARITH, FA, "dst = dst + src. Carry is set above 255.", "ADD A, B") \
X(ADDI,  0x11, "ADD",   F_RI,   2, CAT_ARITH, FA, "dst = dst + immediate.", "ADD A, 10") \
X(ADC,   0x12, "ADC",   F_RR,   2, CAT_ARITH, FA, "dst = dst + src + carry, for multi-byte addition.", "ADC C, D") \
X(SUB,   0x13, "SUB",   F_RR,   1, CAT_ARITH, FA, "dst = dst - src. Carry is set when a borrow occurs.", "SUB A, B") \
X(SUBI,  0x14, "SUB",   F_RI,   2, CAT_ARITH, FA, "dst = dst - immediate.", "SUB A, '0'") \
X(SBB,   0x15, "SBB",   F_RR,   2, CAT_ARITH, FA, "dst = dst - src - carry, for multi-byte subtraction.", "SBB C, D") \
X(MUL,   0x16, "MUL",   F_RR,   6, CAT_ARITH, FA, "16-bit unsigned product: low byte to dst, high byte to src (dropped if dst = src). C and V set if product > 255; Z and N from the low byte.", "MUL A, B") \
X(DIV,   0x17, "DIV",   F_RR,   8, CAT_ARITH, FA, "Unsigned division: quotient to dst, remainder to src (dropped if dst = src). Dividing by zero faults. C and V cleared.", "DIV A, B") \
X(INC,   0x18, "INC",   F_R,    1, CAT_ARITH, FZN, "Adds 1 to a register. Carry is preserved.", "INC A") \
X(DEC,   0x19, "DEC",   F_R,    1, CAT_ARITH, FZN, "Subtracts 1 from a register. Carry is preserved.", "DEC B") \
X(NEG,   0x1A, "NEG",   F_R,    1, CAT_ARITH, FA, "Two's complement negation (0 - r).", "NEG A") \
X(CMP,   0x1B, "CMP",   F_RR,   1, CAT_ARITH, FA, "Computes dst - src and sets flags only. Carry means dst < src (unsigned).", "CMP A, B") \
X(CMPI,  0x1C, "CMP",   F_RI,   2, CAT_ARITH, FA, "Computes dst - immediate and sets flags only.", "CMP A, 100") \
X(AND,   0x20, "AND",   F_RR,   1, CAT_LOGIC, FA, "Bitwise AND. C and V cleared.", "AND A, B") \
X(ANDI,  0x21, "AND",   F_RI,   2, CAT_LOGIC, FA, "Bitwise AND with an immediate mask.", "AND A, 0x0F") \
X(OR,    0x22, "OR",    F_RR,   1, CAT_LOGIC, FA, "Bitwise OR. C and V cleared.", "OR A, B") \
X(ORI,   0x23, "OR",    F_RI,   2, CAT_LOGIC, FA, "Bitwise OR with an immediate mask.", "OR A, 0x20") \
X(XOR,   0x24, "XOR",   F_RR,   1, CAT_LOGIC, FA, "Bitwise exclusive OR. C and V cleared.", "XOR A, A") \
X(XORI,  0x25, "XOR",   F_RI,   2, CAT_LOGIC, FA, "Bitwise exclusive OR with an immediate mask.", "XOR A, 0xFF") \
X(NOT,   0x26, "NOT",   F_R,    1, CAT_LOGIC, FA, "Inverts every bit. C and V cleared.", "NOT A") \
X(TEST,  0x27, "TEST",  F_RR,   1, CAT_LOGIC, FA, "Computes dst AND src and sets flags only.", "TEST A, B") \
X(TESTI, 0x28, "TEST",  F_RI,   2, CAT_LOGIC, FA, "Computes dst AND immediate and sets flags only.", "TEST A, 0b10000000") \
X(SHL,   0x30, "SHL",   F_R,    1, CAT_BIT, FA, "Shifts left one bit. Bit 7 goes to carry.", "SHL A") \
X(SHR,   0x31, "SHR",   F_R,    1, CAT_BIT, FA, "Shifts right one bit. Bit 0 goes to carry.", "SHR A") \
X(ROL,   0x32, "ROL",   F_R,    1, CAT_BIT, FA, "Rotates left one bit. Bit 7 wraps to bit 0 and to carry.", "ROL A") \
X(ROR,   0x33, "ROR",   F_R,    1, CAT_BIT, FA, "Rotates right one bit. Bit 0 wraps to bit 7 and to carry.", "ROR A") \
X(SETBIT,0x34, "SETBIT",F_RBIT, 2, CAT_BIT, 0, "Sets bit n (0-7) of a register.", "SETBIT A, 3") \
X(CLRBIT,0x35, "CLRBIT",F_RBIT, 2, CAT_BIT, 0, "Clears bit n (0-7) of a register.", "CLRBIT A, 3") \
X(JMP,   0x40, "JMP",   F_A,    3, CAT_FLOW, 0, "Jumps to an address.", "JMP again") \
X(JZ,    0x41, "JZ",    F_A,    3, CAT_FLOW, 0, "Jumps if Z = 1 (equal / zero).", "JZ done") \
X(JNZ,   0x42, "JNZ",   F_A,    3, CAT_FLOW, 0, "Jumps if Z = 0 (not equal).", "JNZ again") \
X(JC,    0x43, "JC",    F_A,    3, CAT_FLOW, 0, "Jumps if C = 1 (below, after CMP).", "JC smaller") \
X(JNC,   0x44, "JNC",   F_A,    3, CAT_FLOW, 0, "Jumps if C = 0 (above or equal, after CMP).", "JNC bigger") \
X(JN,    0x45, "JN",    F_A,    3, CAT_FLOW, 0, "Jumps if N = 1 (negative).", "JN negative") \
X(JP,    0x46, "JP",    F_A,    3, CAT_FLOW, 0, "Jumps if N = 0 (positive or zero).", "JP positive") \
X(CALL,  0x47, "CALL",  F_A,    5, CAT_FLOW, 0, "Pushes the return address (high byte first) and jumps.", "CALL print_digit") \
X(RET,   0x48, "RET",   F_NONE, 4, CAT_FLOW, 0, "Pops a return address from the stack into PC.", "RET") \
X(LOOP,  0x49, "LOOP",  F_A,    4, CAT_FLOW, 0, "Decrements C and jumps if C is not zero. Flags unchanged.", "LOOP again") \
X(HLT,   0x4A, "HLT",   F_NONE, 1, CAT_FLOW, 0, "Halts the CPU until reset.", "HLT") \
X(IN,    0x50, "IN",    F_RPORT,3, CAT_IO, 0, "Reads an I/O port into a register. Default port is 1 (keyboard).", "IN A, KEY") \
X(OUT,   0x51, "OUT",   F_RPORT,3, CAT_IO, 0, "Writes a register to an I/O port. Default port is 0 (text).", "OUT A, LED") \
X(PRINT, 0x52, "PRINT", F_A,    6, CAT_IO, 0, "Prints the zero-terminated string at an address. Costs 1 extra cycle per character.", "PRINT msg") \
X(PRINTR,0x53, "PRINT", F_R,    6, CAT_IO, 0, "Prints a register as an unsigned decimal number.", "PRINT A") \
X(INPUT, 0x54, "INPUT", F_R,    3, CAT_IO, 0, "Waits for a key press and stores its code in a register.", "INPUT A") \
X(BRK,   0x60, "BRK",   F_NONE, 1, CAT_SYS, 0, "Pauses execution in the debugger.", "BRK") \
X(WAIT,  0x61, "WAIT",  F_I,    2, CAT_SYS, 0, "Idles for n extra cycles and marks the end of a frame. In continuous run the simulator pauses about 16 ms per unit.", "WAIT 4") \
X(CLEAR, 0x62, "CLEAR", F_NONE, 4, CAT_SYS, 0, "Clears the text terminal.", "CLEAR") \
X(EI,    0x63, "EI",    F_NONE, 1, CAT_SYS, Z8_FLAG_I, "Enables interrupts (I = 1).", "EI") \
X(DI,    0x64, "DI",    F_NONE, 1, CAT_SYS, Z8_FLAG_I, "Disables interrupts (I = 0).", "DI") \
X(RETI,  0x65, "RETI",  F_NONE, 5, CAT_SYS, Z8_FLAGS_ALL, "Returns from an interrupt, restoring flags and PC.", "RETI")

#define Z8_ENUM(id, ...) OP_##id,
typedef enum { Z8_ISA_LIST(Z8_ENUM) OP_COUNT } Z8Op;

typedef struct {
    Z8Op op;
    uint8_t opcode;
    const char *mnemonic;
    Z8Form form;
    uint8_t length;
    uint8_t cycles;
    Z8Category cat;
    uint8_t flags;
    const char *behavior;
    const char *example;
} Z8InsnDef;

typedef struct {
    const Z8InsnDef *def;
    uint16_t addr;
    uint8_t bytes[4];
    uint8_t reg;   /* primary register */
    uint8_t reg2;  /* source or index register */
    uint16_t imm;  /* immediate, port, bit or address */
} Z8Insn;

typedef enum { DEC_OK, DEC_BAD_OPCODE, DEC_BAD_OPERAND } Z8DecodeStatus;

extern const Z8InsnDef z8_isa[OP_COUNT];
const Z8InsnDef *z8_isa_lookup(uint8_t opcode);
int z8_isa_is_mnemonic(const char *name);
int z8_form_length(Z8Form f);
const char *z8_form_syntax(Z8Form f);
const char *z8_form_encoding(Z8Form f);
const char *z8_category_name(Z8Category c);
void z8_flags_mask_text(uint8_t mask, char *out);
/* Decode from `bytes` (must contain at least `length` bytes once the opcode is known). */
Z8DecodeStatus z8_decode(const uint8_t *bytes, uint16_t addr, Z8Insn *out);
int z8_encode(const Z8InsnDef *def, int reg, int reg2, uint16_t imm, uint8_t out[4]);
#endif
