# Keyboard and Accessibility

## Navigation

| Key | Action |
|---|---|
| `Tab` / `Shift+Tab` | Next / previous control |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Next / previous pane |
| Arrow keys | Move between controls in the same pane |
| `Enter` / `Space` | Activate the focused control |
| `PgUp` / `PgDn` | Scroll the current pane or view |
| `Esc` | Leave the editor, terminal, text field or focused control |
| `F12` | Open or close the FILE menu |
| `Ctrl+1` .. `Ctrl+7` | Switch view |

Inside the editor `Tab` inserts spaces. Press `Ctrl+Tab` to leave, or `Esc` and then `Tab`. The focused control has a high-contrast outline, and lists scroll to keep it visible.

On the welcome screen, `1`-`5` choose an entry and `Esc` returns to the open program. In the FILE menu use the arrows or `Tab`, then `Enter`.

## Shortcuts

| Key | Action |
|---|---|
| `F5` / `F8` | Run or pause |
| `F6` | Pause |
| `Shift+F5` | Stop |
| `F7` | Assemble |
| `F9` | Toggle breakpoint |
| `F10` / `F11` / `Shift+F11` | Step over / into / out |
| `Ctrl+R` | Reset |
| `F1` | Reference for the current instruction |
| `Ctrl+G` | Go to address |
| `Ctrl+N` / `Ctrl+O` | New / open |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / save as |
| `Ctrl+E` | Export |
| `Ctrl+B` | Toggle sidebar |

**Editor:** `Ctrl+A/C/X/V`, `Ctrl+Z`, `Ctrl+Y` or `Ctrl+Shift+Z`, `Ctrl+/` comment, `Ctrl+D` duplicate line, `Ctrl` with arrows, Home, End or Backspace for larger moves.

**Memory grid:** arrows and `PgUp`/`PgDn` move; hex digits edit the selected byte.

**Terminal:** characters, Enter, Backspace and arrows go to the simulated keyboard.

## Display

The interface follows the Windows display scale of the monitor it is on. Three dark themes are available in the FILE menu, and CPU animation can be turned off in the CPU view.

## Remaining limitations

- The interface is custom-drawn and exposes no UI Automation data, so screen readers and other assistive tools cannot inspect it. Native file and message dialogs remain accessible. `z8tool` offers a text-only way to assemble, run and check programs.
- Windows high-contrast themes and the separate Windows text-size setting are not followed. There is no light theme and no in-app zoom.
- Panel splitters can only be moved with the mouse.
- Some mouse targets have a keyboard alternative instead of a focus stop: the gutter (`F9`), the help strip (`F1`) and the memory overview strip (`Ctrl+G`).
- Tooltips appear only on mouse hover.
- The LOG and ISA description panes scroll only with the mouse. The ISA list itself is reachable with the keyboard.
- In the TRACE and MACHINE lists only rows currently on screen can take focus. Use `PgUp`/`PgDn` to reach others.
- The register panel has many stops because each bit is a control. `Ctrl+Tab` skips past it.
- After `Esc` leaves the editor, `Tab` starts again at the first control. `Ctrl+1` returns to the editor.
- Guided tour buttons form the last pane; `Ctrl+Shift+Tab` from the toolbar reaches them.
- Text fields support typing, Backspace and paste only.
