# ZERO-8 Architecture

ZERO-8 is a fictional 8-bit load/store-style microprocessor with a 16-bit address space.

## Registers

| Register | Width | Reset | Purpose |
|---|---|---|---|
| A, B, C, D | 8 | 0 | General purpose. `LOOP` uses C as its counter. |
| PC | 16 | 0x8000 | Address of the next instruction. The loader sets it to the program entry. |
| SP | 16 | 0x8000 | Address of the most recently pushed byte. |
| F | 8 | 0 | Flags. |
| IR | 8 | 0 | Opcode of the last executed instruction. |

The machine also keeps 64-bit cycle, instruction and interrupt counters, a halted flag and a fault record.

## Flags

| Bit | Flag | Meaning |
|---|---|---|
| 0 | Z | Result is zero |
| 1 | C | Carry out of addition, borrow in subtraction, or bit shifted out |
| 2 | N | Bit 7 of the result |
| 3 | V | Signed overflow |
| 4 | I | Interrupts enabled |

Bits 5-7 are always zero. After `CMP a, b`, Z means a == b and C means a < b (unsigned).

## Stack

The stack occupies 0x7C00-0x7FFF and grows downward. A push decrements SP and then writes. Return addresses are pushed high byte first, so they sit in memory little-endian.

## Execution

`z8_step()` performs one fetch-decode-execute cycle:

1. If an interrupt is pending and I = 1, service it instead.
2. Fetch the opcode and operands at PC.
3. Decode them with the shared table in `src/core/isa.h`.
4. Validate every precondition, then apply the effects.
5. Advance PC, add the cycle cost and tick the timer.

Each step fills a `Z8Activity` record describing which components were used. The trace and the CPU view are driven only by this record.

## Faults

Faults are atomic: registers, memory and I/O are unchanged and PC still points at the faulting instruction.

| Fault | Cause |
|---|---|
| Invalid opcode | Undefined opcode |
| Invalid memory access | Access to unmapped memory, write to ROM, address beyond 0xFFFF, or an unterminated `PRINT` string (limit 1024) |
| Division by zero | `DIV` with a zero divisor |
| Stack overflow | Push below 0x7C00 |
| Stack underflow | Pop above 0x7FFF |
| Invalid program counter | Executing or jumping into non-executable memory |
| Invalid operand | Bad register number, bit > 7, unknown port, or invalid `DISP` command |

## Interrupts

Writing n to the `TIMER` port raises an interrupt every n*64 cycles. When I = 1 the CPU pushes PC, then the flags, clears I and jumps to the vector (default 0xBF00, set through `VECL`/`VECH`). Entry costs 6 cycles. `RETI` restores flags and PC. Only one interrupt can be pending.

## Execution engine

`asm/execution.asm` implements run, pause, stop, step, step over and step out. Stop freezes the machine for inspection; a new run requires a reset. Speed presets range from 1 to 5000 instructions per second, plus MAX. At MAX, `WAIT n` pauses the runner for about 16 ms per unit. This pacing affects only the viewer, never the machine state.

## Host assembly

The whole core (CPU, instruction decoding, memory, I/O and execution engine) is written in x86-64 NASM under `asm/`. The headers in `src/core` and `src/hardware` declare its interface, which follows the Windows x64 ABI. Addition, subtraction, multiplication and shifts run on the host's 8-bit registers, and the ZERO-8 flags are taken from the host flags. The tests compare them exhaustively with a C reference.
