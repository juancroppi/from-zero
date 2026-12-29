# FROM ZERO

*A Journey Into the Machine.*

FROM ZERO is a native Windows application for learning how computers work. It simulates **ZERO-8**, a fictional 8-bit computer, and gives you an editor, assembler, debugger and hardware inspector in one window. Write assembly, run the machine code it produces, and watch every register, flag and byte change.

It is aimed at students and curious programmers who want to see what happens below a high-level language. No prior assembly experience is needed.

> **Screenshot placeholder:** the main workspace, with the library on the left, the editor in the centre, registers on the right and the terminal below.

## Quick start

1. Download `FromZero-1.0.0-win-x64.zip` and extract it to any folder.
2. Run `FromZero.exe`.
3. Choose **START THE GUIDED TOUR** (or press `1`).

There is nothing to install, and the application never uses the network. The executables are not code-signed, so Windows SmartScreen may show a warning on first launch.

**Requirements:** 64-bit (x64) Windows. Tested on Windows 11. Other versions of Windows have not been verified.

## Features

- **Simulator:** ZERO-8 CPU with 60 instruction encodings, flags, a bounded stack, a timer interrupt and precise faults.
- **Assembler and disassembler** generated from one shared instruction table.
- **Editor** with syntax highlighting, inline machine code, breakpoints and live error checking.
- **Debugger** with step into, over and out, breakpoints, a 1024-entry execution trace, a call stack, and editable registers, flags and memory.
- **Memory inspector** in hex, decimal, binary and ASCII, with search.
- **Animated CPU datapath** driven by what each instruction actually did.
- **Hardware:** text terminal, keyboard, 8 LEDs and a 32x32 pixel display.
- **Learning:** 25 example programs, 4 challenges checked against hidden tests, a guided tour and 9 lessons.
- **Comfort:** keyboard navigation, per-monitor DPI scaling, resizable panels, three themes and an optional CRT effect. Preferences and progress are remembered.

> **Screenshot placeholder:** the CPU view showing the datapath of the last executed instruction.

> **Screenshot placeholder:** Pong running in the HARDWARE view.

## Running examples

In the application, pick a program from the **LIBRARY** tab and press `F5` to run it or `F11` to step through it. All examples are built in, and the same files ship in the `examples` folder.

From a terminal:

```powershell
.\z8tool.exe examples\beginner\01_hello.z8asm
.\z8tool.exe examples\intermediate\12_sorting.z8asm
.\z8tool.exe examples\advanced\18_calculator.z8asm -k '12*7|q'
```

## Documentation

### For users

- [User guide](docs/user_guide.md): getting started, files, debugging, lessons, challenges and settings
- [Keyboard and accessibility](docs/accessibility.md): every shortcut, keyboard navigation and known gaps
- [Instruction set reference](docs/instruction_set.md)
- [Assembler reference](docs/assembler.md)

### For developers

- [ZERO-8 architecture](docs/architecture.md)
- [Memory map and I/O](docs/memory_map.md)
- [Binary encoding](docs/binary_encoding.md)
- [File formats](docs/file_formats.md)
- [Developer notes](docs/development.md): internals, testing, versioning and packaging
- [Software architecture](docs/software_architecture.md) (Spanish): code layout, internals and how to extend the project
- [Build guide](docs/build.md) (Spanish): toolchain, building, testing and packaging

## ZERO-8 architecture

ZERO-8 is an 8-bit load/store-style processor with a 16-bit address space.

| Component | Description |
|---|---|
| Registers | Four 8-bit general registers `A`-`D`; 16-bit `PC` and `SP` |
| Flags | `Z` zero, `C` carry/borrow, `N` negative, `V` overflow, `I` interrupts enabled |
| Memory | 64 KB address space. Programs load at `0x8000`; the 1 KB stack sits below it |
| Instructions | 1 to 4 bytes, each with a fixed cycle cost |
| I/O | 12 ports, also memory-mapped at `0xF080`; framebuffer at `0xF000` |
| Interrupts | One timer interrupt with a configurable vector |
| Faults | Invalid operations stop the CPU without changing its state |

## Instruction set overview

| Group | Instructions |
|---|---|
| Data movement | `NOP` `MOV` `LDI` `LDM` `STM` `PUSH` `POP` `XCHG` |
| Arithmetic | `ADD` `ADC` `SUB` `SBB` `MUL` `DIV` `INC` `DEC` `NEG` `CMP` |
| Logic | `AND` `OR` `XOR` `NOT` `TEST` |
| Bits | `SHL` `SHR` `ROL` `ROR` `SETBIT` `CLRBIT` |
| Control flow | `JMP` `JZ` `JNZ` `JC` `JNC` `JN` `JP` `CALL` `RET` `LOOP` `HLT` |
| I/O | `IN` `OUT` `PRINT` `INPUT` |
| System | `BRK` `WAIT` `CLEAR` `EI` `DI` `RETI` |

```asm
start:
    LDI C, 3            ; LOOP counts down in C
again:
    PRINT C
    PRINT newline
    LOOP again
    HLT

newline: .asciz "\n"
```

## Command-line tool

`z8tool` assembles and runs programs without the interface.

```
z8tool program.z8asm [-n max] [-k keys]   Run a program
z8tool program.z8asm -o out.z8bin         Assemble to a binary
z8tool program.z8asm -d                   Print a disassembly
z8tool program.z8asm -c challenge_id      Check a challenge solution
z8tool --docs docs/instruction_set.md     Regenerate the ISA reference
z8tool --version                          Print the version
z8tool --help                             Show usage
```

- `-n` limits execution (default 1,000,000 instructions).
- `-k` supplies up to 32 keystrokes; `|` means Enter.
- Input can be `.z8asm` or `.fzproj`.
- Exit codes: `0` success, `1` assembly error, fault, file error or failed challenge, `2` invalid arguments. Reaching the instruction limit exits with `0`.

`FromZero.exe program.z8asm` opens a file directly in the application.

## Building from source

You need CMake 3.20 or newer, NASM, and an x86-64 C compiler. LLVM-MinGW with Ninja is the verified toolchain. Settings for MinGW-w64 GCC and MSVC are included but untested.

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

This configures a Release build in `build\`, runs the tests and copies both executables to `dist\`. To also create the release folder and ZIP:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package.ps1
```

Manual build:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Project structure

```
asm/                 x86-64 NASM core: CPU, memory, I/O, execution engine
src/core/            C interface to the core and the instruction set table
src/hardware/        C interface to I/O ports, display and keyboard
src/assembler/       Lexer, parser, assembler, disassembler
src/debugger/        Debug session and trace
src/project/         File formats, library, challenges, settings
src/i18n/            Spanish and English translations
src/platform/        Win32 dialogs, clipboard and folders
src/ui/              Renderer, widgets, editor, window and panels
examples/            Programs and challenges (embedded at build time)
res/                 Icon, manifest and version resource
tests/               Unit, audit, release and headless UI tests
tools/               z8tool, packaging, icon and live-test scripts
docs/                User and technical documentation
build.ps1            Build and test
```

## Known limitations

- Windows x64 only. Verified on Windows 11; other versions are untested.
- The executables are unsigned.
- The editor accepts ASCII text only. The interface can display Latin-1 characters in file names; other characters appear as `?`, although such paths still work.
- Screen readers cannot read the custom-drawn interface. See [accessibility](docs/accessibility.md).
- Loading a binary disassembles it linearly, so embedded data may appear as instructions.
- A challenge solution saved to disk and reopened is an ordinary program. Use `z8tool -c` to check it.
- The FILES panel lists up to 64 files.
- Only one program can be open per window.

## License

[MIT](LICENSE). Copyright (c) 2026 FROM ZERO contributors.
