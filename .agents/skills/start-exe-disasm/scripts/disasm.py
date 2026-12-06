#!/usr/bin/env python3
"""Standalone 16-bit NE disassembler & Data6 xref tool for START.EXE (no DOSBox required).

Run:
    uv run --with capstone python3 .agents/skills/start-exe-disasm/scripts/disasm.py func 1010:939c
"""

from __future__ import annotations

import argparse
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_16, Cs

SEG_LABEL = {1: "1000", 2: "1008", 3: "1010", 4: "1018", 5: "1020", 6: "1028"}
LABEL_SEG = {v: k for k, v in SEG_LABEL.items()}


def find_pckell_set(explicit: str | None = None) -> Path:
    cands: list[Path] = []
    if explicit:
        cands.append(Path(explicit))
    if env := os.environ.get("KELLOGG_ORIGINAL_DIR"):
        cands.append(Path(env))
    cwd = Path.cwd().resolve()
    for p in [cwd, *cwd.parents]:
        cands.extend([p / "original", p.parent / "original"])
    try:
        common = Path(
            subprocess.check_output(["git", "rev-parse", "--git-common-dir"], text=True, stderr=subprocess.DEVNULL).strip()
        ).resolve()
        cands.append(common.parent.parent / "original")
    except Exception:
        pass
    for c in cands:
        f = c / "PCKELL.SET"
        if f.is_file():
            return f
    raise FileNotFoundError("PCKELL.SET not found; pass --original-dir or set KELLOGG_ORIGINAL_DIR.")


def extract_start_exe(pckell_set: Path) -> bytes:
    """Extract START.EXE directly from PCKELL.SET -> PCKELL.PRE into /tmp cache."""
    key = hashlib.sha256(pckell_set.read_bytes()).hexdigest()[:16]
    cached = Path("/tmp/kellogg-disasm-cache") / key / "START.EXE"
    if cached.is_file():
        return cached.read_bytes()
    with tempfile.TemporaryDirectory(prefix="kellogg_pre_") as d:
        subprocess.run(["unzip", "-o", "-q", str(pckell_set), "PCKELL.PRE", "-d", d], check=True)
        pre = Path(d, "PCKELL.PRE").read_bytes()
    off = 0
    while off < len(pre):
        nlen = pre[off]
        name = pre[off + 1 : off + 1 + nlen].decode("ascii")
        fsize, = struct.unpack_from("<I", pre, off + 256)
        if name == "START.EXE":
            exe = pre[off + 260 : off + 260 + fsize]
            cached.parent.mkdir(parents=True, exist_ok=True)
            cached.write_bytes(exe)
            return exe
        off += 260 + fsize
    raise RuntimeError("START.EXE not found inside PCKELL.PRE")


def parse_ne_segments(exe: bytes) -> dict[int, tuple[bytes, dict[int, str]]]:
    """Return {seg_num (1..7): (raw_bytes, {src_off: target_label})}."""
    e = struct.unpack_from("<I", exe, 0x3C)[0]
    ne = exe[e:]
    cseg, = struct.unpack_from("<H", ne, 0x1C)
    segtab, = struct.unpack_from("<H", ne, 0x22)
    align = 1 << struct.unpack_from("<H", ne, 0x32)[0]
    out: dict[int, tuple[bytes, dict[int, str]]] = {}
    for i in range(cseg):
        off_sec, length, flags, _min_alloc = struct.unpack_from("<HHHH", ne, segtab + i * 8)
        foff = off_sec * align
        data = exe[foff : foff + length] if foff > 0 else b""
        relocs: dict[int, str] = {}
        if (flags & 0x0100) and foff > 0:
            nreloc, = struct.unpack_from("<H", exe, foff + length)
            pos = foff + length + 2
            for _ in range(nreloc):
                _st, rf, so, t1, t2 = struct.unpack_from("<BBHHH", exe, pos)
                pos += 8
                lbl = f"{SEG_LABEL.get(t1 & 0xFF, f'Seg{t1 & 0xFF}')}:{t2:04x}" if (rf & 3) == 0 else f"ext({rf & 3},{t1},{t2})"
                cur = so
                while True:
                    relocs[cur] = lbl
                    if rf & 4:
                        break
                    nxt, = struct.unpack_from("<H", data, cur)
                    if nxt == 0xFFFF:
                        break
                    cur = nxt
        out[i + 1] = (data, relocs)
    return out


def parse_addr(spec: str) -> tuple[int, int]:
    s = spec.strip().lower()
    if ":" in s:
        seg_s, off_s = s.split(":", 1)
        return (LABEL_SEG[seg_s] if seg_s in LABEL_SEG else int(seg_s, 0)), int(off_s, 16)
    return 3, int(s, 16)


def main() -> int:
    ap = argparse.ArgumentParser(description="Static 16-bit NE disassembler for START.EXE.")
    ap.add_argument("--original-dir", default=None)
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_f = sub.add_parser("func", help="Disassemble seg:off (e.g. 1010:939c)")
    p_f.add_argument("addr")
    p_f.add_argument("--len", type=lambda x: int(x, 0), default=0x80)
    p_f.add_argument("--until-ret", action="store_true")

    p_x = sub.add_parser("xref", help="Find xrefs to a Data6 offset across Code1..Code4")
    p_x.add_argument("offset", type=lambda x: int(x, 0))
    p_x.add_argument("--segs", default="1,2,3,4")

    p_d = sub.add_parser("data", help="Dump initialized Data6 bytes or u16 words")
    p_d.add_argument("offset", type=lambda x: int(x, 0))
    p_d.add_argument("--len", type=lambda x: int(x, 0), default=64)
    p_d.add_argument("--words", action="store_true")

    args = ap.parse_args()
    segs = parse_ne_segments(extract_start_exe(find_pckell_set(args.original_dir)))
    md = Cs(CS_ARCH_X86, CS_MODE_16)

    if args.cmd == "func":
        seg_num, start = parse_addr(args.addr)
        data, relocs = segs[seg_num]
        lbl = SEG_LABEL.get(seg_num, f"Seg{seg_num}")
        end = min(len(data), start + args.len)
        print(f"=== {lbl}:{start:04x}..{end:04x} ===")
        for insn in md.disasm(data[start:end], start):
            r = next((f"  ; -> {relocs[o]}" for o in range(insn.address, insn.address + insn.size) if o in relocs), "")
            print(f"  {lbl}:{insn.address:04x}  {insn.bytes.hex():<16s}  {insn.mnemonic} {insn.op_str}{r}")
            if args.until_ret and insn.mnemonic in ("ret", "retf", "iret"):
                break
    elif args.cmd == "xref":
        off = args.offset
        pat = struct.pack("<H", off)
        needle = f"0x{off:x}"
        print(f"=== Xrefs to Data6:0x{off:04x} ===")
        hits = 0
        for seg_num in [int(x) for x in args.segs.split(",") if x.strip()]:
            data, _ = segs[seg_num]
            lbl = SEG_LABEL.get(seg_num, f"Seg{seg_num}")
            pos, seen = 0, set()
            while (idx := data.find(pat, pos)) != -1:
                pos = idx + 1
                w0, w1 = max(0, idx - 16), min(len(data), idx + 8)
                for insn in md.disasm(data[w0:w1], w0):
                    if insn.address <= idx < insn.address + insn.size and insn.address not in seen and needle in insn.op_str.lower():
                        seen.add(insn.address)
                        print(f"  {lbl}:{insn.address:04x}  {insn.bytes.hex():<16s}  {insn.mnemonic} {insn.op_str}")
                        hits += 1
        print(f"Total xrefs: {hits}")
    elif args.cmd == "data":
        chunk = segs[6][0][args.offset : args.offset + args.len]
        print(f"=== Data6:0x{args.offset:04x} ({len(chunk)} bytes) ===")
        if args.words:
            words = [struct.unpack_from("<H", chunk, i)[0] for i in range(0, len(chunk) - 1, 2)]
            for i in range(0, len(words), 8):
                print(f"  0x{args.offset + i * 2:04x}: " + " ".join(f"{w:04x}" for w in words[i : i + 8]))
        else:
            for i in range(0, len(chunk), 16):
                row = chunk[i : i + 16]
                print(f"  0x{args.offset + i:04x}: {' '.join(f'{b:02x}' for b in row):<47s}  {''.join(chr(b) if 32 <= b < 127 else '.' for b in row)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
