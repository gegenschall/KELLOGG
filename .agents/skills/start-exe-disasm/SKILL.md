---
name: start-exe-disasm
description: >-
  Use this skill to statically disassemble functions, resolve NE relocations,
  find Data6 global cross-references, or dump initialized tables (animations,
  CRTC, dialogs) from the original 1994 MS-DOS START.EXE without running DOSBox.
---

# `START.EXE` Static Disassembly & Xrefs

Read-only 16-bit NE disassembler backed by Capstone (`uv run --with capstone`).
Extracts `START.EXE` directly from `../original/PCKELL.SET` into an ephemeral
`/tmp` cache — **no DOSBox-X or `SETUP.EXE` required**.

## Segment Addressing (Ghidra NE Mapping)

| Selector | Seg | Role |
|---|---|---|
| `1000:xxxx` | 1 | `Code1` — startup, main 70 Hz gameplay loop (`094f`/`0c86`), map, dialogs, cheats |
| `1008:xxxx` | 2 | `Code2` — intro, main menu, options, character switch, tallies, credits |
| `1010:xxxx` | 3 | `Code3` — core gameplay engine, physics, enemies, bosses, Mode X renderer, IRQ0 |
| `1018:xxxx` | 4 | `Code4` — `KELLOGG.INI`, Sound Blaster mixer, TFMX player, VFS |
| `1020:xxxx` | 5 | `Code5` — Borland Pascal 7.0 RTL |
| `1028:xxxx` | 6 | `Data6` — initialized globals (`0x0000..0x7047`) + BSS (`0x7048..0xDA8B`) |

## Commands

Run via [disasm.py](./scripts/disasm.py):

```bash
# Disassemble a function with resolved NE far-call relocations (default seg: 1010 / Code3)
uv run --with capstone python3 .agents/skills/start-exe-disasm/scripts/disasm.py func 1010:939c --len 0x90
uv run --with capstone python3 .agents/skills/start-exe-disasm/scripts/disasm.py func 1010:4b4f --until-ret

# Find all Code1..Code4 instructions referencing a Data6 offset
uv run --with capstone python3 .agents/skills/start-exe-disasm/scripts/disasm.py xref 0x7526

# Dump initialized Data6 bytes or u16 LE animation tables
uv run --with capstone python3 .agents/skills/start-exe-disasm/scripts/disasm.py data 0x645e --len 32 --words
```

For live 70 Hz runtime verification, memory diffing, or mid-frame tracepoints,
pair this with the `gameplay-probe` skill.
