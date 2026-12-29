# Assembler Reference

```
label:  MNEMONIC operand, operand   ; comment
```

Mnemonics, registers and symbols are case-insensitive. The default origin is 0x8000 and execution starts at the first instruction unless `.entry` is given.

## Literals

`42`, `0x2A`, `$2A`, `0b101010`, `'A'`, `'\n'`. A single `_` may separate digits (`0b1010_0101`). Escapes: `\n \r \t \0 \e \b \\ \' \"`.

## Expressions

Operators `+ - * / % & | ^ ~ << >>`, parentheses, `$` (current address), `lo(x)` and `hi(x)`. 8-bit immediates accept -128..255. Intermediate results must stay within ±0xFFFFFF and shift counts within 0..16. All branches use absolute 16-bit addresses.

## Operands

- `[expr]` memory, `[expr+R]` or `[R+expr]` or `[R]` indexed memory.
- `OUT r` defaults to port TEXT and `IN r` to port KEY.

## Directives

| Directive | Effect |
|---|---|
| `.org addr` | Set the output address |
| `.entry addr` | Set the entry point |
| `.db` / `.byte` / `.ascii` | Emit bytes and strings |
| `.asciz` / `.str` | Same, followed by a zero byte |
| `.dw` / `.word` | Emit 16-bit words |
| `.ds n[, fill]` / `.space` | Reserve n bytes |
| `.equ NAME, v` or `NAME = v` | Define a constant |

Constants may refer to symbols defined later. `.org` and `.ds` values must be known when they are reached.

## Built-in symbols

All port names, `RAM` (0x0000), `FB` (0xF000), `MMIO` (0xF080), `ROM` (0xFF00), and `KEY_UP`, `KEY_DOWN`, `KEY_LEFT`, `KEY_RIGHT`, `KEY_ENTER`, `KEY_ESC`. User symbols take precedence.
