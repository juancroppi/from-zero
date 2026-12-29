# Binary Encoding

Every instruction starts with a one-byte opcode. The high nibble groups instructions by category: 0x0 data, 0x1 arithmetic, 0x2 logic, 0x3 bits, 0x4 control flow, 0x5 I/O, 0x6 system. 16-bit addresses are little-endian.

| Form | Syntax | Bytes |
|---|---|---|
| none | `OP` | `op` |
| r | `OP r` | `op rr` |
| r, r | `OP dst, src` | `op ds` |
| r, imm8 | `OP r, imm8` | `op rr ii` |
| r, bit | `OP r, bit` | `op rr bb` |
| r, port | `OP r[, port]` | `op rr pp` |
| load | `OP r, [addr]` | `op rr lo hi` |
| store | `OP [addr], r` | `op rr lo hi` |
| indexed load | `OP r, [addr+x]` | `op rx lo hi` |
| indexed store | `OP [addr+x], r` | `op rx lo hi` |
| imm8 | `OP imm8` | `op ii` |
| addr | `OP addr` | `op lo hi` |

- `rr`: register number 0-3 (A-D).
- `ds`, `rx`: primary register in the high nibble, second register in the low nibble.
- `bb`: bit index 0-7. `pp`: port number.

Example: `LDI A, 10` is `02 00 0A`, `ADD A, B` is `10 01`, `JMP 0x8010` is `40 10 80`.

The single source of truth is the `Z8_ISA_LIST` macro in `src/core/isa.h`.
