# QUIRKS.md

Intentional divergences from 1994 MS-DOS `START.EXE` bugs and workarounds.

## Ground Enemies on Slopes

In `START.EXE` (`Code3:0x682c..0x685f`), enemies have no slope-surface height math and slope tiles (`0x70`) have `quad_mask == 0`. To keep leaping enemies from falling through slopes into the dirt underneath, `START.EXE` resets `vy = -2.0 px/f` (`air_state = -1`) on every frame while feet overlap a slope tile, causing ants to pogo-bounce off slopes (and gain extra height when entering near the bottom of a tile).

## ESC on Last Life

In `START.EXE` (`Code1:0x1067..0x1073`), pressing `ESC` during gameplay normally restores the level-start score/item snapshot and returns to the Overworld Map without losing a life (as documented in `READ.ME`). However, `START.EXE` also checks `(esc_pressed != 0 && lives == 1)` and jumps to the Game Over path when pressing `ESC` on your last life. This reimplementation keeps returning to the Overworld Map without losing a life on `lives == 1`, matching `READ.ME`.

## Cheat Level Select Down-Wrap

In `START.EXE` (`Code1:0x0e89..0x0e92`), pressing Down on level `0` decrements `[0xc7e4]` to `0xFFFF`, which fails the unsigned `<= 21` check and resets back to `0` instead of wrapping to `21`. This reimplementation wraps symmetrically across `0..21` in both directions.
