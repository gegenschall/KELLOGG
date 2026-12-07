# QUIRKS.md

Intentional divergences from 1994 MS-DOS `START.EXE` bugs and workarounds.

## Ground Enemies on Slopes

In `START.EXE` (`Code3:0x682c..0x685f`), enemies have no slope-surface height math and slope tiles (`0x70`) have `quad_mask == 0`. To keep leaping enemies from falling through slopes into the dirt underneath, `START.EXE` resets `vy = -2.0 px/f` (`air_state = -1`) on every frame while feet overlap a slope tile, causing ants to pogo-bounce off slopes (and gain extra height when entering near the bottom of a tile).
