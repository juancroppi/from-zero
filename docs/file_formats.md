# File Formats

## .z8asm
Plain-text assembly source. Library examples begin with optional metadata comments: `; @name`, `@level`, `@desc`, `@expect`, `@concepts`, `@speed` and `@goal`.

## .fzproj
A text header followed by the source:

```
FROMZERO-PROJECT 1
name=demo
speed=6
breaks=4,12
--- source ---
start:
    HLT
```

`breaks` lists 1-based source lines. Unknown keys are ignored. Projects are saved by default in `Documents\FromZero`.

## .z8bin

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Magic `Z8BN` |
| 4 | 1 | Version (1) |
| 5 | 1 | Reserved (0) |
| 6 | 2 | Load address |
| 8 | 2 | Entry address |
| 10 | 2 | Payload length |
| 12 | 2 | Fletcher-16 checksum of the payload |
| 14 | n | Payload |

All fields are little-endian.

## .bin and .lst
`.bin` is the raw image, loaded at 0x8000. `.lst` is a text listing of addresses, bytes and source.

## settings.ini

Stored in `%LOCALAPPDATA%\FromZero\settings.ini`, or `%FROMZERO_HOME%\settings.ini` when that variable is set.

```
FROMZERO-SETTINGS 1
theme=0
crt=0
show_side=1
show_bytes=1
cpu_animate=1
mem_fmt=0
left_w=230
right_w=290
bottom_h=230
lang=0
lessons=0
solved=c1_double,c2_countdown
```

`theme` is 0-2, `mem_fmt` is 0-3, `lang` is 0 for Spanish (default) or 1 for English, panel sizes are in unscaled pixels, `lessons` is a bit mask and `solved` lists challenge ids. Unknown keys are ignored and out-of-range values keep their defaults. A missing, oversized (over 16 KB), binary or unrecognised file yields the defaults. Files are written to a `.fztmp` sibling and then moved into place.
