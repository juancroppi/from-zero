# User Guide

## Starting

Extract the ZIP anywhere and run `FromZero.exe`. The welcome screen offers five choices, selectable with the mouse or keys `1`-`5`:

1. **Start the guided tour** walks through a small program.
2. **Explore examples** opens the library.
3. **New program** starts from a short template.
4. **Open program** loads a file.
5. **Learn the architecture** opens the lessons.

Click the logo in the top-left corner to return to this screen.

## Language

The application starts in Spanish. Switch between Español and English with the buttons at the top right of the welcome screen or with **Idioma / Language** in the FILE menu. The choice is remembered. Instructions, registers, port names and labels in example code stay the same in both languages. This guide uses the English names.

## The workspace

- The **toolbar** builds and controls execution. `-` and `+` change the speed.
- The **sidebar** holds the library, your saved files and the instruction reference.
- The **centre** has seven views: CODE, CPU, MEMORY, MACHINE, HARDWARE, INFO and LEARN.
- The **right panel** shows registers, flags and execution state.
- The **bottom panel** shows the terminal, trace, messages and log.

Drag the borders between panels to resize them.

## Writing and running

Write ZERO-8 assembly in the editor. Errors are marked as you type and listed under MESSAGES. `F7` assembles, `F5` runs and `F1` looks up the instruction under the cursor.

```asm
start:
    LDI A, 6
    LDI B, 7
    MUL A, B
    PRINT A          ; prints 42
    HLT
```

While a program is running, typing goes to the simulated keyboard. Press `Esc` to leave it.

## Debugging

- `F11` steps one instruction, `F10` steps over a call and `Shift+F11` steps out.
- `F9` or a click in the gutter toggles a breakpoint.
- `Shift+F5` stops the machine for inspection. `Ctrl+R` resets it.
- While paused, click a register, bit or flag to change it. In MEMORY, select a byte and type two hex digits.

## Files

| Extension | Contents |
|---|---|
| `.fzproj` | Source, breakpoints and speed |
| `.z8asm` | Plain assembly source |
| `.z8bin` | Machine code with a header and checksum |
| `.bin` | Raw machine code |
| `.lst` | Assembly listing (export only) |

`Ctrl+S` saves, `Ctrl+Shift+S` saves under a new name and `Ctrl+E` exports. Choose the format in the dialog's file type list. You can also drop a file onto the window.

Projects are kept in `Documents\FromZero` by default. **OPEN FOLDER** in the FILES tab shows that folder.

## Lessons

Open LEARN (`Ctrl+7`). A lesson is marked `[x]` when you finish it with **NEXT** or **TRY A PROGRAM**.

## Challenges

Challenges are at the end of the library. Your solution is checked when the program halts, or when you press **CHECK**. The checker runs it on a separate machine with the visible input and five hidden ones, so the code has to compute the answer. Any approach that produces the right output passes.

- **Double It** and **Countdown:** keep the instruction that loads `A`. The checker replaces that value. Double It does not allow `MUL`.
- **Count the Bits** and **Sum of Evens:** keep the `value` and `nums` data labels.
- Each test must reach `HLT` within 50,000 instructions.

If a test fails, the banner shows the input, the expected output and what your program printed.

## Settings

The FILE menu (`F12`) controls the sidebar, the machine code column, the CRT effect and the theme (Phosphor, Amber, Ice). These choices, panel sizes, the memory format, CPU animation and your progress are saved automatically in `%LOCALAPPDATA%\FromZero\settings.ini`.

To reset everything, close the application and delete that file.

### Portable data

Set the `FROMZERO_HOME` environment variable to keep projects and settings in one folder:

```bat
set FROMZERO_HOME=D:\FromZeroData
FromZero.exe
```

## Removing

Delete the application folder. To remove your data too, delete `%LOCALAPPDATA%\FromZero` and `Documents\FromZero`.
