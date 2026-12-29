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
