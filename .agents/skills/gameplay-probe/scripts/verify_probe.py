#!/usr/bin/env python3
"""5-layer self-verification suite for the lean gameplay-probe API."""

from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

from probe import (
    ENTITY_SLOTS,
    ENTITY_STRIDE,
    IN_ALT,
    IN_RIGHT,
    IN_SPACE,
    SCRATCH_USER,
    AsmHook,
    NeFile,
    ProbeSession,
    Tracepoint,
    diff_snapshots,
    ensure_dos_install,
    find_original_dir,
)


def _load_srb(orig: Path, name: str) -> dict[int, tuple[int, int, int, int, int, bytes]]:
    with tempfile.TemporaryDirectory(prefix="kellogg_srb_") as d:
        subprocess.run(["unzip", "-o", "-q", str(orig / "PCKELL.SET"), "PCKELL.PRE", "-d", d], check=True)
        pre = Path(d, "PCKELL.PRE").read_bytes()
    off, srb = 0, None
    while off < len(pre):
        nlen = pre[off]
        fn = pre[off + 1 : off + 1 + nlen].decode("ascii")
        fsz, = struct.unpack_from("<I", pre, off + 256)
        if fn == name:
            srb = pre[off + 260 : off + 260 + fsz]
            break
        off += 260 + fsz
    assert srb is not None
    out, p = {}, 258
    while p < len(srb):
        sid, ox, oy, w, h, _mir, tr, _ = struct.unpack_from("<HHHHHBBB", srb, p)
        p += 13
        out[sid] = (ox, oy, w, h, tr, srb[p : p + w * h])
        p += w * h
    return out


def main() -> int:
    orig = find_original_dir()
    inst = ensure_dos_install(orig)

    # Layer 0: Unpatched headless boot
    print("[Layer 0] Unpatched START.EXE headless boot...", end=" ", flush=True)
    env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    r = subprocess.run(
        [
            "dosbox-x", "-fastlaunch", "-silent", "-nogui", "-nomenu", "-noconfig", "-noautoexec",
            "-set", "dosbox quit warning=false", "-set", "cpu core=dynamic", "-set", "cpu cycles=fixed 25000",
            "-set", "dosbox memsize=16", "-time-limit", "4",
            "-c", f"mount c {inst}", "-c", "c:", "-c", "start.exe -S -I", "-c", "exit",
        ],
        env=env, capture_output=True, text=True,
    )
    assert "640x400" in (r.stdout + r.stderr) and "DYNREC:Can't run code" not in (r.stdout + r.stderr)
    print("PASS")

    # Layer 1: COM1 transport + Data6 static ground truth
    print("[Layer 1] COM1 transport & Data6 static match...", end=" ", flush=True)
    raw_d6 = bytes(NeFile((inst / "START.EXE").read_bytes()).segs[5][0])
    with ProbeSession(original_dir=orig) as s:
        for off, ln in ((0x0000, 128), (0x645E, 64), (0x6ED0, 64)):
            assert s.read_ds(off, ln) == raw_d6[off : off + ln], f"Mismatch at Data6:0x{off:04x}"
    print("PASS (256/256 bytes exact)")

    # Layer 2: 70 Hz physics & timing cross-check
    print("[Layer 2] 70 Hz physics & timing...", end=" ", flush=True)
    with ProbeSession(original_dir=orig) as s:
        assert s.start_level(1, char_id=0)[0] == 0
        p0 = s.read_player()
        for t in range(1, 71):
            s.step(0)
            if t == 69:
                assert s.read_core_state()["timer_sec"] == 599
            elif t == 70:
                assert s.read_core_state()["timer_sec"] == 598
        for k in range(1, 16):
            s.step(IN_RIGHT)
            assert s.read_player()["vx_fp"] == min(k * 0x2000, 0x18000)
        saw_sprint = False
        for _ in range(15):
            s.step(IN_RIGHT | IN_ALT)
            p = s.read_player()
            if p["vx_fp"] > 0x28000:
                assert p["sprint_flag"] == 0xFF
                saw_sprint = True
        assert saw_sprint and s.read_player()["vx_fp"] == 0x30000
        s.teleport_player(p0["x_fp"] / 65536, p0["y_fp"] / 65536)
        s.step(0)
        s.step(IN_SPACE)
        vy1 = s.read_player()["vy_fp"]
        assert s.read_player()["air_state"] == -1 and vy1 in (-0x4A000, -0x48000)
        s.step(IN_SPACE)
        assert s.read_player()["vy_fp"] == vy1 + 0x2000
        s.step(0)
        assert s.read_player()["vy_fp"] in (-0x20000, -0x1E000)
    print("PASS (70Hz timer, accel/sprint caps, jump cut exact)")

    # Layer 3: Visual VGA Mode X pixel match vs TONY.SRB
    print("[Layer 3] Visual VGA Mode X vs TONY.SRB...", end=" ", flush=True)
    sprs = _load_srb(orig, "TONY.SRB")
    with ProbeSession(original_dir=orig) as s:
        s.start_level(1, char_id=0)
        res = []
        for lbl, inp in (("walk", IN_RIGHT), ("walk2", IN_RIGHT), ("jump", IN_SPACE)):
            s.step(inp)
            st, pl = s.read_core_state(), s.read_player()
            fb, _ = s.capture_vga_playfield()
            ox, oy, w, h, tr, pix = sprs[pl["sprite_id"]]
            sx0, sy0 = (pl["x_fp"] >> 16) - st["cam_x"] - ox, (pl["y_fp"] >> 16) - st["cam_y"] - oy
            tot = sum(1 for b in pix if b != tr)
            hit = sum(
                1 for y in range(h) for x in range(w)
                if pix[y * w + x] != tr and (fb[(sy0 + y) * 320 + (sx0 + x)] & 0x7F) == (pix[y * w + x] & 0x7F)
            )
            assert hit == tot and tot > 100, f"{lbl}: {hit}/{tot}"
            res.append(f"{lbl}={hit}/{tot}")
    print(f"PASS ({', '.join(res)})")

    # Layer 4A: Mid-frame tracepoint non-interference + custom .code16 ASM hook
    print("[Layer 4A] Tracepoint non-interference + custom ASM...", end=" ", flush=True)
    seq = [IN_RIGHT] * 10 + [IN_RIGHT | IN_SPACE] * 5 + [IN_RIGHT] * 15
    clean: list[bytes] = []
    with ProbeSession(original_dir=orig) as s:
        s.start_level(1, char_id=0)
        for inp in seq:
            s.step(inp)
            clean.append(s.read_ptr(0xBD6E, 0, ENTITY_SLOTS * ENTITY_STRIDE))
    tp = Tracepoint(event_id=7, offset=0x4B4F, displaced_len=3)
    hk = AsmHook(offset=0x4B52, displaced_len=3, asm_code=f"inc word ptr [{SCRATCH_USER}]")
    inst_snaps, hits = [], 0
    with ProbeSession(original_dir=orig, tracepoints=[tp], custom_hooks=[hk]) as s:
        s.start_level(1, char_id=0)
        s.write_u16(SCRATCH_USER, 0)
        for inp in seq:
            _, evs = s.step(inp)
            hits += len(evs)
            inst_snaps.append(s.read_ptr(0xBD6E, 0, ENTITY_SLOTS * ENTITY_STRIDE))
        cnt = s.read_u16(SCRATCH_USER)
    assert clean == inst_snaps and hits > 0 and cnt == hits
    print(f"PASS (bit-identical EntityPool; 1010:4b4f hits={hits}, ASM counter={cnt})")

    # Layer 4B: Blind Krokodil boss discovery (W1L7)
    print("[Layer 4B] Blind Krokodil boss discovery (W1L7)...", end=" ", flush=True)
    by_ent: dict[tuple[int, str], list[tuple[int, bytes]]] = defaultdict(list)
    with ProbeSession(original_dir=orig) as s:
        s.start_level(7, char_id=1)
        for f in range(1, 261):
            s.step(0)
            for e in s.read_entities():
                if e["z_layer"] != 2:
                    by_ent[(e["slot"], e["update_fn"])].append((f, bytes.fromhex(e["raw_hex"])))
    found = None
    for (slot, ufn), snaps in by_ent.items():
        if 0x9272 <= int(ufn, 16) <= 0x9657:
            d = diff_snapshots(snaps)
            if 0x2C in d and d[0x2C][0] == "discrete-state" and len(d[0x2C][1]) >= 2:
                found = (slot, ufn, d[0x2C][1])
                break
    assert found is not None
    print(f"PASS (slot={found[0]} fn={found[1]} +0x2c: {' -> '.join(f'f{f}:{v}' for f, v in found[2][:5])})")

    print("\nALL 5 VERIFICATION LAYERS PASSED!")
    return 0


if __name__ == "__main__":
    sys.exit(main())
