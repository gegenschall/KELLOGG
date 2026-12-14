# QUIRKS.md

Intentional divergences from 1994 MS-DOS `START.EXE` bugs and workarounds.

## Ground Enemies on Slopes

In `START.EXE` (`Code3:0x682c..0x685f`), enemies have no slope-surface height math and slope tiles (`0x70`) have `quad_mask == 0`. To keep leaping enemies from falling through slopes into the dirt underneath, `START.EXE` resets `vy = -2.0 px/f` (`air_state = -1`) on every frame while feet overlap a slope tile, causing ants to pogo-bounce off slopes (and gain extra height when entering near the bottom of a tile).

## ESC on Last Life

In `START.EXE` (`Code1:0x1067..0x1073`), pressing `ESC` during gameplay normally restores the level-start score/item snapshot and returns to the Overworld Map without losing a life (as documented in `READ.ME`). However, `START.EXE` also checks `(esc_pressed != 0 && lives == 1)` and jumps to the Game Over path when pressing `ESC` on your last life. This reimplementation keeps returning to the Overworld Map without losing a life on `lives == 1`, matching `READ.ME`.

## Cheat Level Select Down-Wrap

In `START.EXE` (`Code1:0x0e89..0x0e92`), pressing Down on level `0` decrements `[0xc7e4]` to `0xFFFF`, which fails the unsigned `<= 21` check and resets back to `0` instead of wrapping to `21`. This reimplementation wraps symmetrically across `0..21` in both directions.

## Krokodil Hit Count Persistence Across Lives

In `START.EXE`, `FUN_1010_958e` (Krokodil spawn) does not reset `[0xc9e4]` (hit count); `[0xc9e4]` is only zeroed on initial level entry (`Code1:0x1508`). Unlike Schlange (`8f57`) and Dragon (`971d`), dying and respawning in `W1L7` preserves previous hits dealt to Krokodil. This reimplementation resets Krokodil's hit count on full level respawn for consistency with the other bosses.

## Dragon Aim-Tier Threshold Order & Late-Death Guard

In `START.EXE` (`Code3:0x9a1f..0x9a45`), after rolling a fireball-mode altitude `y` in `[250..344]`, the code tests `y > 280` (Tier 0) before `y > 310` (Tier 1), making Tier 1 (`vx = -1.25, vy = +0.5`, head pose `0x0392`, fireball sprites `0x039d..0x039f`) unreachable dead code. This reimplementation checks `y > 310` first so all three tiers are reachable, stores `aim_tier` per fireball instance instead of reading a single global, and guards the head stomp handler (`Code3:0x9696`) with `hp > 0` so the dragon cannot wrap `0 -> 0xFFFF` if stomped after its death flash expires.
