# Developer Notes

## Layers

`zero8` is a static library with no UI: core, hardware, assembler, debugger and project code. The core and hardware are implemented in NASM (`asm/`); `tools/gen_asm.c` generates their view of the C struct layouts and instruction table at build time. `FromZero`, `z8tool` and the tests link against it. The interface is an immediate-mode UI drawn into a software framebuffer. Dialogs, clipboard and folders sit behind `src/platform/windows/win32_platform.h`, which the headless UI tests replace with stubs.

## Challenge validation

`z8_challenge_check()` in `src/project/challenge.c` runs a solution on a private machine for six cases, the first being the visible one.

- Register-input challenges overwrite `A` immediately after the first instruction that writes it.
- Memory-input challenges overwrite the data bytes at a fixed label before execution.
- Each case is limited to 50,000 instructions and must halt with the expected output. Trailing whitespace is ignored.
- The only instruction restriction is that Double It rejects an executed `MUL`.

To add a challenge, create a file in `examples/challenges/` with `@goal`, add a `Spec` and expected-output rule in `challenge.c`, and add cases to `tests/test_release.c`. The hidden inputs are fixed and visible in the source; they discourage shortcuts but are not tamper-proof.

## Settings

`src/project/settings.c` parses and writes the file described in [file_formats.md](file_formats.md). `app_settings_flush()` writes only when something changed.

## Keyboard navigation

Every call to `ui_clicked()` registers its rectangle as a focus stop. Key handling uses the stops from the previous frame. Use `ui_mouse_clicked()` for targets that should stay mouse-only, `ui_nav_group()` to define `Ctrl+Tab` panes and `ui_nav_region()` for panes that own the keyboard.

## DPI

The manifest requests PerMonitorV2 awareness. On `WM_DPICHANGED` the fonts are rebuilt and the window takes the suggested rectangle. The scale is reduced when needed so that a 1040x680 layout fits the monitor's work area.

## Testing

```powershell
ctest --test-dir build -C Release --output-on-failure
```

`tools\live_test.ps1` drives the real executable and its native dialogs with window messages on a hidden desktop. Add `-Visible` to also test OPEN FOLDER, which briefly opens an Explorer window.

```powershell
powershell -ExecutionPolicy Bypass -File tools\live_test.ps1
```

Offscreen captures for visual checks:

```
FromZero.exe --shot out.bmp [example|welcome|boot|tour|menu] [view] [steps] [w] [h] [bottom|-1] [scale%]
```

## Releasing

1. Update the version in `CMakeLists.txt` and `res/fromzero.manifest`.
2. Regenerate the reference if the ISA changed: `z8tool --docs docs/instruction_set.md`.
3. Run `tools\package.ps1`.

Packaging checks version metadata, rejects imports of non-system DLLs, runs every example and writes `release\FromZero-<version>-win-x64\` plus a ZIP and its SHA-256.

`tools\make_icon.ps1` regenerates `res\fromzero.ico`.

### Distribution choice

FROM ZERO ships as a portable ZIP. It consists of two small executables, needs no registry entries, file associations, services or elevation, and stores user data outside its own folder. An installer would add a build dependency and another thing to sign without solving a real problem.

MinGW builds link the compiler runtime statically. The binaries import only Windows system DLLs and the Universal C Runtime, which is part of Windows 10 and later. The PE header records subsystem 6.0, but that is a linker default and says nothing about support. Only Windows 11 x64 has been tested.
