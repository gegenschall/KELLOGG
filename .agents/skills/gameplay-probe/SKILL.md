---
name: gameplay-probe
description: >-
  Use this skill to empirically probe, trace, or validate gameplay mechanics,
  player physics, animations, enemy AI, boss behavior, hitboxes, or VGA
  rendering against the original 1994 MS-DOS START.EXE running headlessly in
  DOSBox-X at lockstep 70 Hz. Pair with start-exe-disasm to cross-reference
  discovered offsets in x86 disassembly.
---

# Live 70 Hz Empirical Gameplay Probe (`START.EXE`)

Import [probe.py](./scripts/probe.py) from short ad-hoc Python scripts to drive
the real 1994 `START.EXE` inside headless `dosbox-x` over COM1 (`0x3F8`) in exact
70 Hz lockstep. All installs and patches happen in ephemeral `/tmp` directories
sourced from `../original/PCKELL.SET` — never touch git or original files.

## Core Python API ([scripts/probe.py](./scripts/probe.py))

```python
import sys
sys.path.insert(0, ".agents/skills/gameplay-probe/scripts")
from probe import (
    ProbeSession, diff_snapshots, save_indexed_png,
    IN_DOWN, IN_UP, IN_RIGHT, IN_LEFT, IN_ALT, IN_SPACE,
)

with ProbeSession() as s:
    s.start_level(level=1, char_id=0)          # 0..21; char: 0=Tony 1=Smacks 2=Toucan 3=Coco
    # s.teleport_player(x_px, y_px)            # optional instant positioning
    for _ in range(30):
        frame, tps = s.step(IN_RIGHT | IN_ALT) # advance exact 1/70 s tick
        p = s.read_player()                    # x_fp, y_fp, vx_fp, vy_fp, sprite_id, air_state, raw
        ents = s.read_entities()               # all active 120-byte entity slots (+ raw_hex)
        st = s.read_core_state()               # cam_x, cam_y, hp, lives, score, timer_sec
```

### Generic Memory & VGA Primitives
- `s.read_ds(off, n)` / `s.write_ds(off, bytes)` — read/write any range in the 55 KB `Data6` segment (`0x0000..0xDA8C`).
- `s.read_far(seg, off, n)` / `s.write_far(seg, off, bytes)` — read/write any protected-mode `seg:off`.
- `s.read_ptr(ds_ptr_off, off, n)` / `s.write_ptr(...)` — dereference a 4-byte far pointer stored in `Data6` (`0xBD6E` EntityPool, `0xB584` MapBuffer, `0xC178` AreBuffer, `0xB596` SpriteQueue, `0x9E8C` Palette).
- `fb, rgb = s.capture_vga_playfield()` + `save_indexed_png(path, 320, 176, fb, rgb)` — pixel-exact 320×176 Mode X VRAM capture.
- `diff_snapshots([(frame, raw_bytes), ...])` — generic Cheat-Engine-style byte classifier (`counter/timer`, `discrete-state`, `dynamic`) across entity structs or full `Data6` dumps.

## Empirical ↔ Disassembly Investigation Pattern

1. Write a tiny 10–25 line Python script importing `ProbeSession` to warp to the target level/position and step inputs.
2. Print exactly what you need: subpixel deltas (`x_fp / 65536`), animation runs (`sprite_id`, `facing`, `draw_flags`), or `diff_snapshots(...)` on unknown entity bytes / `Data6`.
3. Take any discovered `update_fn` or `Data6` offset straight to the `start-exe-disasm` skill (`disasm.py func` / `disasm.py xref`) to confirm exact formulas and edge cases.
4. For mid-frame events, transient collision probes, SFX calls, or forcing RNG rolls with custom `.code16` assembly, read [references/asm-injection.md](./references/asm-injection.md).

## Key `Data6` Addresses

| Offset | Meaning |
|---|---|
| `0xBD6E` / `0xC7F4` | Far ptr to 64×`0x78`-byte `EntityPool` / player byte offset |
| `0xB584` / `0xB588` / `0xB58A` | Far ptr to `.MAP` words / row bytes (`w*2`) / height |
| `0xC178` / `0xB596` / `0x9E8C` | Far ptrs to `.ARE` pool / sprite queue (`0xC184` count) / 256×4 palette |
| `0xC1C4` / `0xC1C8` | `CamX` / `CamY` (`i16`) |
| `0xC7E4` / `0xB564` | Level (`0..21`) / Character ID (`0..3`) |
| `0xC7FA` / `0xC7FC` / `0xC7F6` / `0xB572` | HP (`0..12`), Lives, Score (`u32`), Timer sec (`599`) |

## Self-Verification

```bash
python3 .agents/skills/gameplay-probe/scripts/verify_probe.py
```
