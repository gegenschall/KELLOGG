# Mid-Frame Tracepoints & Custom `.code16` Assembly Injection

Pass `tracepoints=[...]` and/or `custom_hooks=[...]` to `ProbeSession(...)`
when end-of-frame memory snapshots aren't enough (e.g., logging transient
collision probes, SFX calls, sprite blits, or overriding RNG rolls mid-frame).

## Declarative Tracepoints (`Tracepoint`)

Streams a register + optional memory-slice packet over COM1 every time
execution hits `seg:offset` (`seg=3` for `Code3`, `seg=1` for `Code1`), then
executes the displaced instructions with zero stack/register perturbation:

```python
from probe import ProbeSession, Tracepoint

# Log every floor probe call at 1010:4b4f (3-byte prologue: push ax; push bx; push cx)
tp = Tracepoint(
    event_id=1,
    seg=3,
    offset=0x4B4F,
    displaced_len=3,
    slice_source="none",   # or "es_di" (entity bytes ES:[DI+slice_offset]) / "ds"
    slice_offset=0,
    slice_len=0,
)
with ProbeSession(tracepoints=[tp]) as s:
    s.start_level(1, char_id=0)
    frame, events = s.step(0)
    # Each event: {"event_id", "ax".."sp", "es", "ds", "flags", "hook_off", "extra_hex"}
```

## Custom `.code16` Assembly Hooks (`AsmHook`)

Assembles Intel-syntax 16-bit x86 on the fly via macOS `clang` (automatically
normalizing `call`/`ret`/`retf` to true 16-bit opcodes) and splices a
JMP-in/JMP-back stub into the ephemeral `/tmp/START.EXE`:

```python
from probe import ProbeSession, AsmHook, SCRATCH_USER

# Count calls in reserved scratchpad DS:[0xDA9C..0xDAFF], or force a register/RNG value
hk = AsmHook(
    seg=3,
    offset=0x4B52,
    displaced_len=3,
    asm_code=f"inc word ptr [{SCRATCH_USER}]",
    preserve_regs=True,   # set False when intentionally modifying live registers (e.g. RNG)
    run_displaced=True,   # set False to replace the displaced instructions completely
)
with ProbeSession(custom_hooks=[hk]) as s:
    s.start_level(1, char_id=0)
    s.write_u16(SCRATCH_USER, 0)
    s.step(0)
    print("calls:", s.read_u16(SCRATCH_USER))
```

## Hook Safety Rules

1. Always disassemble the target first via `start-exe-disasm` (`disasm.py func <addr>`) to pick an exact instruction boundary with `displaced_len >= 3`.
2. Never include relative jumps/calls (`jmp`, `jcc`, `call`) or NE relocation sites inside the displaced bytes (`NeFile.patch` raises if a relocation overlaps).
3. Stack-modifying instructions (`push`, `pop`, `enter`) **are** safe in displaced bytes because stubs use JMP-in / JMP-back rather than CALL/RET.
4. Use `DS:[0xDA9C..0xDAFF]` (`SCRATCH_USER`) to pass flags, forced RNG values, or counters between Python (`read_ds`/`write_ds`) and injected assembly.
