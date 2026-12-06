#!/usr/bin/env python3
"""Scrappy, generic 70 Hz COM1 probe API for START.EXE inside headless DOSBox-X.

Import directly from ad-hoc Python scripts:
    from probe import ProbeSession, Tracepoint, AsmHook, diff_series, IN_RIGHT, IN_ALT, IN_SPACE
"""

from __future__ import annotations

import dataclasses
import hashlib
import os
import re
import shutil
import socket
import struct
import subprocess
import tempfile
import time
import zlib
from pathlib import Path
from typing import Any, Sequence

# Reserved scratchpad in Data6 (we bump Data6 min_alloc 0xDA8C -> 0xDB00)
SCRATCH_INIT, SCRATCH_FRAME, SCRATCH_INPUT, SCRATCH_OVERRIDE, SCRATCH_SCAN = (
    0xDA90, 0xDA92, 0xDA94, 0xDA96, 0xDA98,
)
SCRATCH_USER = 0xDA9C  # 0xDA9C..0xDAFF free for custom .code16 hooks

# COM1 binary protocol (5 generic commands + 4 guest events)
MAGIC_EVT, MAGIC_REP = 0xA5, 0x5A
EVT_BOOT, EVT_TICK, EVT_EXIT, EVT_TP = 1, 2, 3, 4
CMD_READ_FAR, CMD_WRITE_FAR, CMD_READ_VGA, CMD_STEP, CMD_QUIT = 1, 2, 3, 4, 5

# 6-bit input bitmask (05-gameplay-and-physics.md)
IN_DOWN, IN_UP, IN_RIGHT, IN_LEFT, IN_ALT, IN_SPACE = 0x01, 0x02, 0x04, 0x08, 0x10, 0x20
INPUT_TOKENS = {
    "idle": 0, "none": 0, "down": IN_DOWN, "up": IN_UP, "right": IN_RIGHT,
    "left": IN_LEFT, "alt": IN_ALT, "sprint": IN_ALT, "fire": IN_ALT,
    "space": IN_SPACE, "jump": IN_SPACE,
}
DEFAULT_CHAR = {0: 0, 1: 0, 7: 1, 8: 3, 14: 3, 15: 2}
ENTITY_STRIDE, ENTITY_SLOTS = 0x78, 64


def parse_input_mask(spec: str | int) -> int:
    if isinstance(spec, int):
        return spec
    mask = 0
    for tok in re.split(r"[+|,]", spec.lower()):
        tok = tok.strip()
        if tok:
            mask |= int(tok, 16) if tok.startswith("0x") else INPUT_TOKENS[tok]
    return mask


# -------------------- Ephemeral DOS Environment --------------------

def find_original_dir(explicit: str | Path | None = None) -> Path:
    cands: list[Path] = [Path(explicit)] if explicit else []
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
        if (c / "PCKELL.SET").is_file() and (c / "SETUP.EXE").is_file():
            return c.resolve()
    raise FileNotFoundError("PCKELL.SET + SETUP.EXE not found; pass --original-dir or set KELLOGG_ORIGINAL_DIR.")


def ensure_dos_install(original_dir: str | Path | None = None) -> Path:
    """Run SETUP.EXE headlessly once into /tmp/kellogg-probe-cache/<hash>/KELLOGG."""
    orig = find_original_dir(original_dir)
    key = hashlib.sha256((orig / "PCKELL.SET").read_bytes()).hexdigest()[:16]
    cache_root = Path("/tmp/kellogg-probe-cache") / key
    inst = cache_root / "KELLOGG"
    req = ("PCKELL.DAT", "START.EXE", "RTM.EXE", "DPMI16BI.OVL", "KELLOGG.INI")
    if all((inst / n).is_file() and (inst / n).stat().st_size > 0 for n in req):
        return inst

    shutil.rmtree(cache_root, ignore_errors=True)
    cache_root.mkdir(parents=True, exist_ok=True)
    env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    proc = subprocess.Popen(
        [
            "dosbox-x", "-fastlaunch", "-silent", "-nogui", "-nomenu", "-noconfig", "-noautoexec", "-nolog",
            "-set", "dosbox quit warning=false", "-set", "cpu core=dynamic", "-set", "cpu cycles=max",
            "-time-limit", "90", "-c", f"mount a {orig}", "-c", f"mount c {cache_root}",
            "-c", "a:", "-c", "autotype -w 0.8 -p 0.3 enter enter", "-c", "setup.exe", "-c", "exit",
        ],
        env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    try:
        deadline, last_sz, stable = time.monotonic() + 85.0, -1, 0
        while time.monotonic() < deadline and proc.poll() is None:
            dat, pre = inst / "PCKELL.DAT", inst / "PCKELL.PRE"
            if dat.is_file() and (inst / "START.EXE").is_file() and not pre.exists():
                sz = dat.stat().st_size
                if sz > 2_000_000 and sz == last_sz:
                    stable += 1
                    if stable >= 3:
                        break
                else:
                    last_sz, stable = sz, 0
            time.sleep(0.25)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=3.0)

    if (orig / "KELLOGG.INI").is_file():
        shutil.copy2(orig / "KELLOGG.INI", inst / "KELLOGG.INI")
    if (inst / "PCKELL.SET").exists() and (inst / "PCKELL.SET").stat().st_size == 0:
        (inst / "PCKELL.SET").unlink()
    if not all((inst / n).is_file() and (inst / n).stat().st_size > 0 for n in req):
        raise RuntimeError(f"Headless SETUP.EXE install incomplete in {inst}")
    return inst


# -------------------- .code16 Assembler & NE Patcher --------------------

@dataclasses.dataclass
class Tracepoint:
    event_id: int
    offset: int
    displaced_len: int
    seg: int = 3               # 1 (Code1) or 3 (Code3)
    slice_source: str = "none" # "none", "es_di", "ds"
    slice_offset: int = 0
    slice_len: int = 0


@dataclasses.dataclass
class AsmHook:
    offset: int
    displaced_len: int
    asm_code: str
    seg: int = 3
    preserve_regs: bool = True
    run_displaced: bool = True


def _normalize_code16(asm: str) -> str:
    """Fix LLVM .intel_syntax + .code16 emitting 0x66 (32-bit) on call/ret/retf."""
    regs = {"ax", "bx", "cx", "dx", "si", "di", "bp", "sp", "eax", "ebx", "ecx", "edx"}
    out = []
    for line in asm.splitlines():
        code = line.partition("//")[0]
        for stmt in code.split(";"):
            s = stmt.strip()
            if not s:
                continue
            if re.fullmatch(r"ret", s, re.I):
                out.append("    .byte 0xC3")
            elif re.fullmatch(r"retf", s, re.I):
                out.append("    .byte 0xCB")
            elif m := re.fullmatch(r"ret\s+(0x[0-9a-fA-F]+|\d+)", s, re.I):
                out.append(f"    .byte 0xC2\n    .word {m.group(1)}")
            elif (m := re.fullmatch(r"call\s+([A-Za-z_.][A-Za-z0-9_.$]*)", s, re.I)) and m.group(1).lower() not in regs:
                out.append(f"    .byte 0xE8\n    .word ({m.group(1)}) - (. + 2)")
            else:
                out.append(s)
    return "\n".join(out)


def assemble_code16(asm: str) -> tuple[bytes, dict[str, int]]:
    src = ".intel_syntax noprefix\n.code16\n.text\n" + _normalize_code16(asm) + "\n"
    with tempfile.TemporaryDirectory(prefix="kellogg_asm_") as d:
        sp, op = os.path.join(d, "p.s"), os.path.join(d, "p.o")
        Path(sp).write_text(src, encoding="ascii")
        r = subprocess.run(["clang", "-target", "i386-unknown-none-elf", "-c", sp, "-o", op], capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError(f"clang .code16 failed:\n{r.stderr}\n{src}")
        elf = Path(op).read_bytes()

    shoff, = struct.unpack_from("<I", elf, 0x20)
    shent, shnum, shstr = struct.unpack_from("<HHH", elf, 0x2E)
    sh = lambda i: struct.unpack_from("<IIIIIII", elf, shoff + i * shent)
    shstrtab = elf[sh(shstr)[4] : sh(shstr)[4] + sh(shstr)[5]]
    shname = lambda o: shstrtab[o : shstrtab.index(0, o)].decode("ascii")

    text, text_idx, sym_sec = b"", -1, None
    for i in range(shnum):
        nm, _ty, _fl, _ad, off, sz, link = sh(i)
        name = shname(nm)
        if name == ".text":
            text, text_idx = elf[off : off + sz], i
        elif name == ".symtab":
            sym_sec = (off, sz, link)
        elif name in (".rel.text", ".rela.text") and sz > 0:
            raise RuntimeError(f"Unresolved relocation {name} in .code16 snippet")

    syms: dict[str, int] = {}
    if sym_sec:
        soff, ssz, lidx = sym_sec
        strtab = elf[sh(lidx)[4] : sh(lidx)[4] + sh(lidx)[5]]
        for pos in range(soff, soff + ssz, 16):
            st_name, st_val, _sz, _info, _oth, st_sh = struct.unpack_from("<IIIBBH", elf, pos)
            if st_sh == text_idx and st_name:
                syms[strtab[st_name : strtab.index(0, st_name)].decode("ascii")] = st_val
    return text, syms


class NeFile:
    """Minimal 16-bit NE executable parser/repacker with relocation chain unlinking."""

    def __init__(self, raw: bytes) -> None:
        self.e_lfanew, = struct.unpack_from("<I", raw, 0x3C)
        ne = raw[self.e_lfanew :]
        cseg, self.segtab_rel, align_s = (
            struct.unpack_from("<H", ne, 0x1C)[0],
            struct.unpack_from("<H", ne, 0x22)[0],
            struct.unpack_from("<H", ne, 0x32)[0],
        )
        self.align = 1 << align_s
        self.segs: list[list[Any]] = []  # [data: bytearray, flags, min_alloc, relocs: list[tuple]]
        first_off = len(raw)
        for i in range(cseg):
            sec, ln, fl, ma = struct.unpack_from("<HHHH", ne, self.segtab_rel + i * 8)
            foff = sec * self.align
            if foff:
                first_off = min(first_off, foff)
            data = bytearray(raw[foff : foff + ln]) if foff else bytearray()
            relocs = []
            if (fl & 0x0100) and foff:
                nr, = struct.unpack_from("<H", raw, foff + ln)
                for k in range(nr):
                    relocs.append(struct.unpack_from("<BBHHH", raw, foff + ln + 2 + k * 8))
            self.segs.append([data, fl, ma, relocs])
        self.prefix = bytearray(raw[:first_off])

    def _chain(self, seg_i: int, r: tuple[int, ...]) -> list[int]:
        if r[1] & 4:
            return [r[2]]
        nodes, cur, data = [], r[2], self.segs[seg_i - 1][0]
        while True:
            nodes.append(cur)
            nxt, = struct.unpack_from("<H", data, cur)
            if nxt == 0xFFFF:
                return nodes
            cur = nxt

    def patch(self, seg_i: int, off: int, blob: bytes, unlink: bool = False) -> None:
        seg = self.segs[seg_i - 1]
        end = off + len(blob)
        if unlink:
            kept_r = []
            for r in seg[3]:
                nodes = self._chain(seg_i, r)
                kept = [n for n in nodes if not (off <= n < end)]
                if not kept:
                    continue
                if not (r[1] & 4):
                    for k, n in enumerate(kept):
                        struct.pack_into("<H", seg[0], n, kept[k + 1] if k + 1 < len(kept) else 0xFFFF)
                kept_r.append((r[0], r[1], kept[0], r[3], r[4]))
            seg[3] = kept_r
        for r in seg[3]:
            w = {0: 1, 2: 2, 3: 4, 5: 2, 11: 6, 13: 4}.get(r[0], 4)
            for n in self._chain(seg_i, r):
                if n < end and n + w > off:
                    raise RuntimeError(f"Relocation Seg{seg_i}:0x{n:04x} overlaps patch [0x{off:04x}, 0x{end:04x})")
        seg[0][off:end] = blob

    def append(self, seg_i: int, blob: bytes) -> int:
        seg = self.segs[seg_i - 1]
        base = len(seg[0])
        seg[0].extend(blob)
        seg[2] = max(seg[2], len(seg[0]))
        return base

    def to_bytes(self) -> bytes:
        out = bytearray(self.prefix)
        st_off = self.e_lfanew + self.segtab_rel
        for i, (data, fl, ma, relocs) in enumerate(self.segs):
            if not data:
                sec, ln = 0, 0
            else:
                out.extend(b"\x00" * ((-len(out)) % self.align))
                sec, ln = len(out) // self.align, len(data)
                out.extend(data)
                if fl & 0x0100:
                    out.extend(struct.pack("<H", len(relocs)))
                    for r in relocs:
                        out.extend(struct.pack("<BBHHH", *r))
            struct.pack_into("<HHHH", out, st_off + i * 8, sec, ln, fl, ma)
        return bytes(out)


def _code1_probe_asm() -> str:
    return f"""
com1_init:
    cmp word ptr [{SCRATCH_INIT}], 0x1337
    je .ci_ok
    mov dx, 0x3F9; xor al, al; out dx, al
    mov dx, 0x3FB; mov al, 0x80; out dx, al
    mov dx, 0x3F8; mov al, 0x01; out dx, al
    mov dx, 0x3F9; xor al, al; out dx, al
    mov dx, 0x3FB; mov al, 0x03; out dx, al
    mov dx, 0x3FA; mov al, 0xC7; out dx, al
    mov dx, 0x3FC; mov al, 0x0B; out dx, al
    mov word ptr [{SCRATCH_INIT}], 0x1337
    mov word ptr [{SCRATCH_FRAME}], 0
    mov word ptr [{SCRATCH_INPUT}], 0
    mov word ptr [{SCRATCH_OVERRIDE}], 0
    mov word ptr [{SCRATCH_SCAN}], 0
.ci_ok:
    ret

putc:
    mov ah, al; mov dx, 0x3FD
.wt: in al, dx; test al, 0x20; jz .wt
    mov dx, 0x3F8; mov al, ah; out dx, al
    ret

getc:
    mov dx, 0x3FD
.wr: in al, dx; test al, 0x01; jz .wr
    mov dx, 0x3F8; in al, dx
    ret

getw:
    call getc; mov bl, al; call getc; mov ah, al; mov al, bl
    ret

putw:
    mov bx, ax; mov al, bl; call putc; mov al, bh; call putc
    ret

// seg==0 -> DS, else ES=seg
load_seg:
    test ax, ax; jnz .ls_use
    push ds; pop es; ret
.ls_use:
    mov es, ax; ret

cmd_loop:
.next:
    call getc
    cmp al, {CMD_READ_FAR};  je .c_rf
    cmp al, {CMD_WRITE_FAR}; je .c_wf
    cmp al, {CMD_READ_VGA};  je .c_vga
    cmp al, {CMD_STEP};      je .c_step
    cmp al, {CMD_QUIT};      je .c_quit
    jmp .next

.c_rf:
    call getw; call load_seg
    call getw; push ax
    call getw; mov cx, ax; pop bx
    mov al, {MAGIC_REP}; call putc
    mov al, {CMD_READ_FAR}; call putc
.rf_lp:
    test cx, cx; jz .next
    mov al, byte ptr es:[bx]; call putc
    inc bx; dec cx; jmp .rf_lp

.c_wf:
    call getw; call load_seg
    call getw; push ax
    call getw; mov cx, ax; pop bx
.wf_lp:
    test cx, cx; jz .wf_dn
    call getc; mov byte ptr es:[bx], al
    inc bx; dec cx; jmp .wf_lp
.wf_dn:
    mov al, {MAGIC_REP}; call putc
    mov al, {CMD_WRITE_FAR}; call putc
    jmp .next

.c_vga:
    call getc; push ax
    call getw; push ax
    call getw; mov cx, ax; pop bx; pop ax
    mov dx, 0x3CE; mov ah, al; mov al, 4; out dx, ax
    mov ax, word ptr [0xB582]; mov es, ax
    mov al, {MAGIC_REP}; call putc
    mov al, {CMD_READ_VGA}; call putc
.vg_lp:
    test cx, cx; jz .next
    mov al, byte ptr es:[bx]; call putc
    inc bx; dec cx; jmp .vg_lp

.c_step:
    call getw; mov word ptr [{SCRATCH_INPUT}], ax
    call getw; mov word ptr [{SCRATCH_SCAN}], ax
    mov word ptr [{SCRATCH_OVERRIDE}], 1
    mov al, {MAGIC_REP}; call putc
    mov al, {CMD_STEP}; call putc
    ret

.c_quit:
    mov al, {MAGIC_REP}; call putc
    mov al, {CMD_QUIT}; call putc
    sti; mov ax, 0x4C00; int 0x21

probe_boot:
    push bx; push cx; push dx; push si; push di; push es; pushf; cli
    call com1_init
    mov word ptr [0xC7FC], 3
    mov word ptr [0xC7FA], 12
    mov word ptr [0xC9E4], 0
    mov word ptr [{SCRATCH_FRAME}], 0
    mov al, {MAGIC_EVT}; call putc
    mov al, {EVT_BOOT}; call putc
    call cmd_loop
    mov ax, [0xC7F6]; mov [0x9EE8], ax
    mov ax, [0xC7F8]; mov [0x9EEA], ax
    mov ax, [0xC7FC]; mov [0x9EF0], ax
    mov ax, [0xC7FA]; mov [0x9EF2], ax
    mov ax, [0xC7FE]; mov [0x9EE6], ax
    popf; pop es; pop di; pop si; pop dx; pop cx; pop bx
    mov al, 1
    ret

probe_tick:
    pusha; push es; pushf; cli
    call com1_init
    mov al, {MAGIC_EVT}; call putc
    mov al, {EVT_TICK}; call putc
    mov ax, [{SCRATCH_FRAME}]; call putw
    call cmd_loop
    mov ax, [{SCRATCH_SCAN}]; mov [0xC898], ax
    inc word ptr [{SCRATCH_FRAME}]
    popf; pop es; popa
    dec byte ptr [0xB570]
    ret

probe_exit:
    pusha; push es; pushf; cli
    call com1_init
    mov al, {MAGIC_EVT}; call putc
    mov al, {EVT_EXIT}; call putc
    mov ax, [0xC9C8]; call putw
    mov ax, [0xC9CE]; call putw
    mov ax, [0xC9D0]; call putw
    mov ax, [0xC9D2]; call putw
    call cmd_loop
    popf; pop es; popa
    xor ax, ax; mov [0xC9CE], ax
    ret
"""


def _code3_base_asm() -> str:
    return f"""
input_hook:
    cmp word ptr [{SCRATCH_OVERRIDE}], 0
    je .orig_in
    mov ax, [{SCRATCH_INPUT}]
    retf
.orig_in:
    mov ax, [0xC89A]
    or ax, [0xC1A0]
    retf

tp_putc:
    mov ah, al; mov dx, 0x3FD
.tw: in al, dx; test al, 0x20; jz .tw
    mov dx, 0x3F8; mov al, ah; out dx, al
    ret

tp_putw:
    mov bx, ax; mov al, bl; call tp_putc; mov al, bh; call tp_putc
    ret

// Stack: [bp+4]=slen, +6=soff, +8=ssrc, +10=eid, +12=hook_off, +14..34=flags,ds,es,di,si,bp,sp,bx,dx,cx,ax
tp_emit:
    push bp; mov bp, sp; cli
    mov al, {MAGIC_EVT}; call tp_putc
    mov al, {EVT_TP}; call tp_putc
    mov ax, [bp+10]; call tp_putc
    mov ax, [bp+34]; call tp_putw
    mov ax, [bp+28]; call tp_putw
    mov ax, [bp+32]; call tp_putw
    mov ax, [bp+30]; call tp_putw
    mov ax, [bp+22]; call tp_putw
    mov ax, [bp+20]; call tp_putw
    mov ax, [bp+24]; call tp_putw
    mov ax, [bp+26]; call tp_putw
    mov ax, [bp+18]; call tp_putw
    mov ax, [bp+16]; call tp_putw
    mov ax, [bp+14]; call tp_putw
    mov ax, [bp+12]; call tp_putw
    mov cx, [bp+4]; mov al, cl; call tp_putc
    test cl, cl; jz .td
    mov ax, [bp+8]; cmp al, 1; je .s_es
    mov es, [bp+16]; mov si, [bp+6]; jmp .slp
.s_es:
    mov es, [bp+18]; mov si, [bp+20]; add si, [bp+6]
.slp:
    mov al, byte ptr es:[si]; call tp_putc
    inc si; dec cl; jnz .slp
.td:
    pop bp; ret 10
"""


def patch_start_exe(
    orig: bytes,
    *,
    fast_mode: bool = True,
    tracepoints: Sequence[Tracepoint] = (),
    custom_hooks: Sequence[AsmHook] = (),
) -> bytes:
    ne = NeFile(orig)
    ne.segs[5][2] = max(ne.segs[5][2], 0xDB00)  # Data6 scratchpad 0xDA90..0xDAFF

    c1_blob, c1_sym = assemble_code16(_code1_probe_asm())
    c1_base = ne.append(1, c1_blob)
    ne.patch(1, 0x1416, b"\xB0\x03\x90\x90\x90", unlink=True)  # skip MainMenu
    ne.patch(1, 0x04E4, struct.pack("<BHBB", 0xE8, (c1_base + c1_sym["probe_boot"] - 0x04E7) & 0xFFFF, 0x90, 0x90), unlink=True)
    ne.patch(1, 0x0C86, struct.pack("<BHB", 0xE8, (c1_base + c1_sym["probe_tick"] - 0x0C89) & 0xFFFF, 0x90))
    ne.patch(1, 0x0D69, struct.pack("<BHBB", 0xE8, (c1_base + c1_sym["probe_exit"] - 0x0D6C) & 0xFFFF, 0x90, 0x90))

    c3_blob, c3_sym = assemble_code16(_code3_base_asm())
    c3_base = ne.append(3, c3_blob)
    ne.patch(3, 0xAF38, struct.pack("<BH", 0xE9, (c3_base + c3_sym["input_hook"] - 0xAF3B) & 0xFFFF) + b"\x90" * 5)

    if fast_mode:
        ne.patch(1, 0x0C74, b"\x6A\x01")  # 1-frame fade-in (full palette)
        ne.patch(3, 0x3D83, b"\xCB")      # skip VSync spin-wait

    tp_emit_by_seg = {3: c3_base + c3_sym["tp_emit"]}
    for tp in tracepoints:
        if tp.seg not in tp_emit_by_seg:
            b, sy = assemble_code16(_code3_base_asm())
            tp_emit_by_seg[tp.seg] = ne.append(tp.seg, b) + sy["tp_emit"]
        disp = bytes(ne.segs[tp.seg - 1][0][tp.offset : tp.offset + tp.displaced_len])
        saddr = len(ne.segs[tp.seg - 1][0])
        src_c = {"none": 0, "es_di": 1, "ds": 2}[tp.slice_source]
        pre, _ = assemble_code16(
            f"pusha; push es; push ds; pushf; push {tp.offset & 0xFFFF}; push {tp.event_id & 0xFF}; "
            f"push {src_c}; push {tp.slice_offset & 0xFFFF}; push {tp.slice_len & 0xFF}; "
            "nop; nop; nop; popf; pop ds; pop es; popa"
        )
        stub = bytearray(pre)
        ni = stub.index(b"\x90\x90\x90")
        stub[ni : ni + 3] = struct.pack("<BH", 0xE8, (tp_emit_by_seg[tp.seg] - (saddr + ni + 3)) & 0xFFFF)
        stub.extend(disp)
        stub.extend(struct.pack("<BH", 0xE9, (tp.offset + tp.displaced_len - (saddr + len(stub) + 3)) & 0xFFFF))
        ne.append(tp.seg, bytes(stub))
        ne.patch(tp.seg, tp.offset, struct.pack("<BH", 0xE9, (saddr - (tp.offset + 3)) & 0xFFFF) + b"\x90" * (tp.displaced_len - 3))

    for hk in custom_hooks:
        disp = bytes(ne.segs[hk.seg - 1][0][hk.offset : hk.offset + hk.displaced_len])
        saddr = len(ne.segs[hk.seg - 1][0])
        body = (f"pusha; push es; push ds; pushf\n{hk.asm_code}\npopf; pop ds; pop es; popa" if hk.preserve_regs else hk.asm_code)
        stub = bytearray(assemble_code16(body)[0])
        if hk.run_displaced:
            stub.extend(disp)
        stub.extend(struct.pack("<BH", 0xE9, (hk.offset + hk.displaced_len - (saddr + len(stub) + 3)) & 0xFFFF))
        ne.append(hk.seg, bytes(stub))
        ne.patch(hk.seg, hk.offset, struct.pack("<BH", 0xE9, (saddr - (hk.offset + 3)) & 0xFFFF) + b"\x90" * (hk.displaced_len - 3))

    return ne.to_bytes()


# -------------------- Host COM1 Probe Session --------------------

class LoopExitError(Exception):
    def __init__(self, c9c8: int, c9ce: int, c9d0: int, c9d2: int) -> None:
        self.flags = {"clear": c9c8, "death": c9ce, "pause": c9d0, "esc": c9d2}
        super().__init__(f"Gameplay loop exited: {self.flags}")


class ProbeSession:
    """Lockstep 70 Hz TCP/COM1 session driving patched START.EXE in headless DOSBox-X."""

    def __init__(
        self,
        *,
        original_dir: str | Path | None = None,
        fast_mode: bool = True,
        tracepoints: Sequence[Tracepoint] = (),
        custom_hooks: Sequence[AsmHook] = (),
        timeout: float = 20.0,
        cycles: str = "fixed 25000",
    ) -> None:
        self.original_dir, self.fast_mode, self.timeout, self.cycles = original_dir, fast_mode, timeout, cycles
        self.tracepoints, self.custom_hooks = list(tracepoints), list(custom_hooks)
        self._tmp: Path | None = None
        self._srv: socket.socket | None = None
        self._conn: socket.socket | None = None
        self._proc: subprocess.Popen[bytes] | None = None
        self._buf = bytearray()
        self.frame = -1
        self.in_boot = False

    def __enter__(self) -> ProbeSession:
        inst = ensure_dos_install(self.original_dir)
        patched = patch_start_exe(
            (inst / "START.EXE").read_bytes(),
            fast_mode=self.fast_mode, tracepoints=self.tracepoints, custom_hooks=self.custom_hooks,
        )
        self._tmp = Path(tempfile.mkdtemp(prefix="kellogg_run_"))
        for n in ("PCKELL.DAT", "RTM.EXE", "DPMI16BI.OVL", "KELLOGG.INI"):
            os.symlink(inst / n, self._tmp / n)
        (self._tmp / "START.EXE").write_bytes(patched)

        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", 0))
        srv.listen(1)
        srv.settimeout(self.timeout)
        port = srv.getsockname()[1]
        self._srv = srv

        env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
        self._proc = subprocess.Popen(
            [
                "dosbox-x", "-fastlaunch", "-silent", "-nogui", "-nomenu", "-noconfig", "-noautoexec", "-nolog",
                "-set", "dosbox quit warning=false", "-set", "cpu core=dynamic", "-set", f"cpu cycles={self.cycles}",
                "-set", "dosbox memsize=16",
                "-set", f"serial serial1=nullmodem server:127.0.0.1 port:{port} transparent:1 rxdelay:0 txdelay:0",
                "-c", f"mount c {self._tmp}", "-c", "c:", "-c", "start.exe -S -I", "-c", "exit",
            ],
            env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        try:
            self._conn, _ = srv.accept()
            self._conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self._conn.settimeout(self.timeout)
            while True:
                if self._recv(1)[0] == MAGIC_EVT:
                    ev = self._recv(1)[0]
                    if ev == EVT_BOOT:
                        self.in_boot = True
                        break
                    raise RuntimeError(f"Unexpected event 0x{ev:02x} before READY_BOOT")
        except Exception:
            self.close()
            raise
        return self

    def __exit__(self, *_: Any) -> None:
        self.close()

    def close(self) -> None:
        if self._conn:
            try:
                self._conn.settimeout(0.5)
                self._conn.sendall(bytes([CMD_QUIT]))
            except Exception:
                pass
            self._conn.close()
            self._conn = None
        if self._srv:
            self._srv.close()
            self._srv = None
        if self._proc:
            if self._proc.poll() is None:
                try:
                    self._proc.wait(timeout=1.0)
                except subprocess.TimeoutExpired:
                    self._proc.kill()
                    self._proc.wait(timeout=2.0)
            self._proc = None
        if self._tmp and self._tmp.exists():
            shutil.rmtree(self._tmp, ignore_errors=True)
            self._tmp = None

    def _recv(self, n: int) -> bytes:
        assert self._conn is not None
        while len(self._buf) < n:
            chunk = self._conn.recv(max(4096, n - len(self._buf)))
            if not chunk:
                raise ConnectionError("DOSBox-X COM1 connection closed unexpectedly.")
            self._buf.extend(chunk)
        out = bytes(self._buf[:n])
        del self._buf[:n]
        return out

    def _expect(self, cmd: int) -> None:
        m, c = self._recv(2)
        if m != MAGIC_REP or c != cmd:
            raise RuntimeError(f"COM1 desync: expected 5A {cmd:02x}, got {m:02x} {c:02x}")

    # Generic memory primitives (seg=0 means DS / Data6)
    def read_far(self, seg: int, off: int, length: int) -> bytes:
        assert self._conn is not None
        out, pos, rem = bytearray(), off, length
        while rem > 0:
            n = min(rem, 16384)
            self._conn.sendall(struct.pack("<BHHH", CMD_READ_FAR, seg & 0xFFFF, pos & 0xFFFF, n))
            self._expect(CMD_READ_FAR)
            out.extend(self._recv(n))
            pos += n
            rem -= n
        return bytes(out)

    def write_far(self, seg: int, off: int, data: bytes) -> None:
        assert self._conn is not None
        if data:
            self._conn.sendall(struct.pack("<BHHH", CMD_WRITE_FAR, seg & 0xFFFF, off & 0xFFFF, len(data)) + data)
            self._expect(CMD_WRITE_FAR)

    def read_ds(self, off: int, length: int) -> bytes:
        return self.read_far(0, off, length)

    def write_ds(self, off: int, data: bytes) -> None:
        self.write_far(0, off, data)

    def read_ptr(self, ds_ptr_off: int, off: int, length: int) -> bytes:
        base_off, seg = struct.unpack("<HH", self.read_ds(ds_ptr_off, 4))
        return self.read_far(seg, (base_off + off) & 0xFFFF, length)

    def write_ptr(self, ds_ptr_off: int, off: int, data: bytes) -> None:
        base_off, seg = struct.unpack("<HH", self.read_ds(ds_ptr_off, 4))
        self.write_far(seg, (base_off + off) & 0xFFFF, data)

    def read_u16(self, off: int) -> int:
        return struct.unpack("<H", self.read_ds(off, 2))[0]

    def write_u16(self, off: int, val: int) -> None:
        self.write_ds(off, struct.pack("<H", val & 0xFFFF))

    def read_vga_plane(self, plane: int, off: int, length: int) -> bytes:
        assert self._conn is not None
        self._conn.sendall(struct.pack("<BBHH", CMD_READ_VGA, plane & 3, off & 0xFFFF, length))
        self._expect(CMD_READ_VGA)
        return self._recv(length)

    def _wait_tick(self) -> tuple[int, list[dict[str, Any]]]:
        tps: list[dict[str, Any]] = []
        while True:
            m, ev = self._recv(2)
            if m != MAGIC_EVT:
                raise RuntimeError(f"Expected 0xA5 event, got 0x{m:02x}")
            if ev == EVT_TP:
                eid = self._recv(1)[0]
                regs = struct.unpack("<12H", self._recv(24))
                elen = self._recv(1)[0]
                extra = self._recv(elen) if elen else b""
                names = ("ax", "bx", "cx", "dx", "si", "di", "bp", "sp", "es", "ds", "flags", "hook_off")
                tps.append({"event_id": eid, **dict(zip(names, regs)), "extra_hex": extra.hex()})
            elif ev == EVT_TICK:
                self.frame, = struct.unpack("<H", self._recv(2))
                return self.frame, tps
            elif ev == EVT_EXIT:
                raise LoopExitError(*struct.unpack("<4H", self._recv(8)))
            else:
                raise RuntimeError(f"Unexpected event 0x{ev:02x}")

    def start_level(self, level: int, *, char_id: int | None = None, hp: int = 12, lives: int = 3, cheat: bool = True) -> tuple[int, list[dict[str, Any]]]:
        assert self.in_boot and self._conn is not None
        self.write_u16(0xC7E4, level)
        self.write_ds(0xB564, bytes([DEFAULT_CHAR.get(level, 0) if char_id is None else char_id]))
        self.write_u16(0xC7FA, hp)
        self.write_u16(0xC7FC, lives)
        self.write_ds(0xC9E0, bytes([1 if cheat else 0]))
        self.in_boot = False
        self._conn.sendall(struct.pack("<BHH", CMD_STEP, 0, 0))
        self._expect(CMD_STEP)
        return self._wait_tick()

    def step(self, input_mask: int | str = 0, scancode: int = 0) -> tuple[int, list[dict[str, Any]]]:
        assert not self.in_boot and self._conn is not None
        self._conn.sendall(struct.pack("<BHH", CMD_STEP, parse_input_mask(input_mask) & 0xFFFF, scancode & 0xFFFF))
        self._expect(CMD_STEP)
        return self._wait_tick()

    def read_core_state(self) -> dict[str, Any]:
        """Read minimal universal frame globals (camera, player slot, hp/lives/score/timer)."""
        b5 = self.read_ds(0xB564, 0x10)
        c1 = self.read_ds(0xC1AC, 0x34)
        c7 = self.read_ds(0xC7E4, 0x1C)
        return {
            "frame": self.frame,
            "level": struct.unpack_from("<H", c7, 0x00)[0],
            "char_id": b5[0x00],
            "timer_sec": struct.unpack_from("<H", b5, 0x0E)[0],
            "ring_x": struct.unpack_from("<H", c1, 0x00)[0],
            "cam_x": struct.unpack_from("<h", c1, 0x18)[0],
            "cam_y": struct.unpack_from("<h", c1, 0x1C)[0],
            "disp_page": struct.unpack_from("<H", c1, 0x22)[0],
            "crtc_off": struct.unpack_from("<H", c1, 0x32)[0],
            "player_off": struct.unpack_from("<H", c7, 0x10)[0],
            "score": struct.unpack_from("<I", c7, 0x12)[0],
            "hp": struct.unpack_from("<H", c7, 0x16)[0],
            "lives": struct.unpack_from("<H", c7, 0x18)[0],
            "flakes": struct.unpack_from("<H", c7, 0x1A)[0],
        }

    def read_entities(self, *, active_only: bool = True, include_raw: bool = True) -> list[dict[str, Any]]:
        pool = self.read_ptr(0xBD6E, 0, ENTITY_SLOTS * ENTITY_STRIDE)
        out = []
        for slot in range(ENTITY_SLOTS):
            raw = pool[slot * ENTITY_STRIDE : (slot + 1) * ENTITY_STRIDE]
            ufn, _are, rfn = struct.unpack_from("<HHH", raw, 0x16)
            if active_only and ufn == 0:
                continue
            x_fp, y_fp, vx_fp, vy_fp = struct.unpack_from("<iiii", raw, 0x00)
            spr, = struct.unpack_from("<H", raw, 0x10)
            ap, _at, ast, acur = struct.unpack_from("<HHHH", raw, 0x1C)
            ent: dict[str, Any] = {
                "slot": slot, "x_fp": x_fp, "y_fp": y_fp, "vx_fp": vx_fp, "vy_fp": vy_fp,
                "sprite_id": spr, "draw_flags": raw[0x14], "z_layer": raw[0x15],
                "update_fn": f"0x{ufn:04x}", "render_fn": f"0x{rfn:04x}",
                "anim_period": ap, "anim_start": f"0x{ast:04x}", "anim_cur": f"0x{acur:04x}",
                "facing": struct.unpack_from("<b", raw, 0x26)[0],
                "air_state": struct.unpack_from("<b", raw, 0x37)[0],
            }
            if include_raw:
                ent["raw_hex"] = raw.hex()
            out.append(ent)
        return out

    def read_player(self) -> dict[str, Any]:
        off = self.read_u16(0xC7F4)
        raw = self.read_ptr(0xBD6E, off, ENTITY_STRIDE)
        x_fp, y_fp, vx_fp, vy_fp = struct.unpack_from("<iiii", raw, 0x00)
        return {
            "slot": off // ENTITY_STRIDE, "x_fp": x_fp, "y_fp": y_fp, "vx_fp": vx_fp, "vy_fp": vy_fp,
            "sprite_id": struct.unpack_from("<H", raw, 0x10)[0], "sprint_flag": raw[0x13],
            "facing": struct.unpack_from("<b", raw, 0x26)[0], "air_state": struct.unpack_from("<b", raw, 0x37)[0],
            "raw": raw,
        }

    def teleport_player(self, x_px: float, y_px: float, *, vx_px: float = 0.0, vy_px: float = 0.0) -> None:
        off = self.read_u16(0xC7F4)
        self.write_ptr(0xBD6E, off, struct.pack("<iiii", *(int(round(v * 65536)) for v in (x_px, y_px, vx_px, vy_px))))

    def capture_vga_playfield(self) -> tuple[bytes, bytes]:
        """Read exact 320x176 Mode X playfield pixels + 256x3 RGB palette from emulated VGA VRAM."""
        st = self.read_core_state()
        base, pel = (st["disp_page"] + st["crtc_off"]) & 0xFFFF, st["ring_x"] & 3
        planes = [self.read_vga_plane(p, base, 84 * 176) for p in range(4)]
        fb = bytearray(320 * 176)
        for sy in range(176):
            rb = sy * 84
            for sx in range(320):
                vx = sx + pel
                fb[sy * 320 + sx] = planes[vx & 3][rb + (vx >> 2)]
        pal_raw = self.read_ptr(0x9E8C, 0, 1024)
        rgb = bytes(((pal_raw[i * 4 + 1 + c] & 0x3F) << 2) | ((pal_raw[i * 4 + 1 + c] & 0x3F) >> 4) for i in range(256) for c in range(3))
        return bytes(fb), rgb


def save_indexed_png(path: Path, width: int, height: int, pixels: bytes, rgb_pal: bytes) -> None:
    def ck(t: bytes, d: bytes) -> bytes:
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    rows = b"".join(b"\x00" + pixels[y * width : (y + 1) * width] for y in range(height))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + ck(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0))
        + ck(b"PLTE", rgb_pal[:768])
        + ck(b"IDAT", zlib.compress(rows, 6))
        + ck(b"IEND", b"")
    )


# -------------------- Tiny Generic Diff Helper --------------------

def classify_series(vals: Sequence[tuple[int, int]]) -> tuple[str, list[tuple[int, int]]]:
    """Classify a [(frame, value)] series as const, counter/timer, discrete-state, or dynamic."""
    if not vals:
        return "empty", []
    trans, deltas = [vals[0]], []
    for (f0, v0), (f1, v1) in zip(vals, vals[1:]):
        if v1 != v0:
            trans.append((f1, v1))
            if f1 == f0 + 1:
                deltas.append(v1 - v0)
    uniq = {v for _, v in vals}
    if len(uniq) == 1:
        return "const", trans
    if deltas and all(d in (1, -1) for d in deltas[:20]):
        return "counter/timer", trans
    if len(uniq) <= 10 and len(trans) <= max(12, len(vals) // 8):
        return "discrete-state", trans
    return "dynamic", trans


def diff_snapshots(snaps: Sequence[tuple[int, bytes]]) -> dict[int, tuple[str, list[tuple[int, int]]]]:
    """Return {byte_offset: (kind, transitions)} for every byte that changes across [(frame, blob)]."""
    if len(snaps) < 2:
        return {}
    n = min(len(b) for _, b in snaps)
    out: dict[int, tuple[str, list[tuple[int, int]]]] = {}
    for off in range(n):
        kind, tr = classify_series([(f, b[off]) for f, b in snaps])
        if kind != "const":
            out[off] = (kind, tr)
    return out

