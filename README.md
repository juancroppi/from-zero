# FROM ZERO

*A Journey Into the Machine.*

FROM ZERO is a native Windows laboratory for ZERO-8, a fictional 8-bit computer. Write assembly, run the resulting machine code, and inspect every register, flag and byte along the way.

## Running

Start `dist\FromZero.exe`. It needs no installation or network access. You can pass a program path on the command line or drop a file onto the window.

## Building

Requirements: CMake 3.20+, NASM, and an x86-64 C compiler (LLVM-MinGW is verified; MinGW-w64 GCC and MSVC settings exist but are untested).

```powershell
.\build.ps1
```

Or manually:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Features

- ZERO-8 CPU with 60 instruction encodings, flags, a bounded stack, a timer interrupt and atomic faults
- Two-pass assembler and disassembler sharing one instruction table
- Editor with syntax highlighting, inline machine code, breakpoints and live error checking
- Debugger: step into/over/out, breakpoints, 1024-entry trace, call stack, editable registers, flags and memory
- Memory inspector (hex, decimal, binary, ASCII) with search
- Animated CPU datapath driven by recorded execution activity
- Terminal, keyboard, 8 LEDs and a 32x32 display
- 25 example programs, 4 challenges, a guided tour and 9 lessons
- Resizable panels, three themes and an optional CRT effect

## Shortcuts

| Key | Action |
|---|---|
| F5 / F8 | Run / pause |
| F6 | Pause |
| Shift+F5 | Stop |
| F7 | Assemble |
| F9 | Toggle breakpoint |
| F10 / F11 / Shift+F11 | Step over / into / out |
| Ctrl+R | Reset |
| F1 | Reference for the current instruction |
| Ctrl+G | Go to address |
| Ctrl+1..7 | Switch view |
| Ctrl+N / O / S / E | New / open / save / export |
| Ctrl+B | Toggle sidebar |
| Ctrl+/ , Ctrl+D | Comment, duplicate line |

While a program runs, typing goes to the ZERO-8 keyboard. Press Esc to return to the editor.

## Command-line tool

```
z8tool program.z8asm [-n max] [-k keys]   run (| in keys means Enter)
z8tool program.z8asm -o out.z8bin         assemble to binary
z8tool program.z8asm -d                   disassemble
z8tool --docs docs/instruction_set.md     regenerate the ISA reference
```

## Documentation

[Architecture](docs/architecture.md) · [Instruction set](docs/instruction_set.md) · [Encoding](docs/binary_encoding.md) · [Memory and I/O](docs/memory_map.md) · [Assembler](docs/assembler.md) · [File formats](docs/file_formats.md)

## Layout

```
asm/            x86-64 NASM routines
src/core        CPU, ISA, memory, execution engine
src/hardware    ports, display, keyboard
src/assembler   lexer, parser, assembler, disassembler
src/debugger    session and trace
src/project     file formats and library
src/ui          renderer, widgets, editor, panels
examples/       programs embedded at build time
tests/          unit, audit and headless UI tests
```

## Limitations

- The editor handles ASCII text only.
- DPI scaling is fixed at startup.
- Loading a binary disassembles it linearly, so embedded data may appear as instructions.
- Challenge progress and theme choice are not saved between sessions.
- Challenges check the printed output (and reject MUL in "Double It"), so a hardcoded answer passes.
- Most interface controls need a mouse.
- The build was verified with LLVM-MinGW. The MSVC settings are included but untested.
