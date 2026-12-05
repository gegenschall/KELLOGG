# AGENTS.md

Guidance for agents working on this repository — a clean C++23 / SDL3 reimplementation of *Tony & Friends in Kellogg's Land* (1994 German MS-DOS).

## Ground Truth & Original Data
- Always load game data directly from the four original floppy files (`PCKELL.SET`, `SETUP.EXE`, `READ.ME`, `KELLOGG.INI`) kept **outside** this repository (e.g. `../original/`, passed via `--data` or `-DKELLOGG_ORIGINAL_DIR=...`). Never pre-extract, convert, or commit original or derived assets into git.
- Reverse-engineering specifications (`01`–`08`) live in the GitHub Wiki (and optionally locally at `../docs/`, outside git). Consult them before implementing formats, palettes, rendering, audio, menus, or gameplay physics.

## Architecture & Strict Layer Boundaries
Keep library dependencies strictly layered with zero cross-layer leakage:

- `src/engine/` (`kellogg_engine`): Pure reusable primitives (indexed framebuffer, software blitter, aspect-preserving viewport, palette fader, 70 Hz tick clock). **Zero** `assets/`, SDL3, or Dear ImGui dependencies.
- `src/assets/` (`kellogg_assets`): All floppy archive unpacking (PKZIP Implode), binary decoders (`.PCC`, `.ICO`, `.SRB`, `.MAP`/`.ARE`, `.TFX`/`.SAM`), tile banks, and asset catalogs. **Zero** rendering, SDL3, or Dear ImGui dependencies.
- `src/audio/` (`kellogg_audio`): SDL-free TFMX synthesizer (`libtfmxaudiodecoder` hidden behind PIMPL), TFHD module builder, and typed `MusicTrack`/`SfxId` catalog.
- `src/presentation/` (`kellogg_presentation`): Pure rendering onto `engine::Blitter` / `engine::Framebuffer` (fonts, tile maps, sprites, HUD, VGA palettes). **Zero** `FloppyArchive`, SDL3, or Dear ImGui dependencies.
- `src/platform/` (`kellogg_platform`) & `src/app/` (`kellogg`): Thin SDL3 window/renderer/audio/input shell and the real game binary. **Strictly zero Dear ImGui, debug UI, or synthetic demos.**
- `src/tools/inspector/` (`kellogg_inspector`): Standalone debug-only executable (`KELLOGG_ENABLE_DEBUG_UI=ON`, excluded from `Release`). Must dogfood `kellogg_assets`, `kellogg_engine`, `kellogg_presentation`, `kellogg_audio`, and `platform::AudioOutput` rather than duplicating asset decoding or rendering logic.

## Tech Stack & Dependencies
- **Language & Build:** C++23 (`CMAKE_CXX_EXTENSIONS OFF`), CMake + Ninja presets (`headless`, `debug`, `sanitize`, `release`).
- **Pinned Dependencies (`cmake/Dependencies.cmake`):** Fetch via `FetchContent` with immutable URLs and SHA-256 hashes (SDL3 static, Catch2 v3, `libtfmxaudiodecoder` private to `kellogg_audio`, Dear ImGui debug-inspector-only).
- **Header Hygiene:** Hide third-party C/platform headers (`SDL3`, `tfmxaudiodecoder.h`) behind PIMPL in public headers so downstream layers stay clean and headless-testable.

## Coding Style & Real-Time Audio Rules
- **Compiler & Static Analysis:** All project targets compile with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`. `.clang-format` and `.clang-tidy` (`WarningsAsErrors: '*'`, Google style, `misc-include-cleaner`, `readability-identifier-naming`, `readability-magic-numbers`) must pass with zero warnings.
- **Constants & Naming:** No magic numbers in `src/`; name constants with `kCamelCase`. Follow `.clang-tidy` naming conventions (`CamelCase` types/functions/methods, `lower_case` variables/members, trailing `_` on private members).
- **Block Spacing:** Leave an empty line after logical blocks (`if`, `for`, `while`, `switch`) in all source files.
- **Audio Thread Safety:** Real-time audio callback paths (`TfmxSynthesizer::RenderStereoS16`, `AudioOutput` callback) must perform **zero heap allocations**, stay `noexcept` (with defensive guards at C callback boundaries), and destroy `AudioOutput` before destroying the synthesizer or calling `SDL_Quit()`.

## Build, Lint & Test Verification
Run these checks before committing:

```bash
# Headless unit tests (no SDL required)
cmake --preset headless && cmake --build --preset headless && ctest --preset headless --output-on-failure

# Debug build, formatting, clang-tidy, and full test suite
cmake --preset debug
cmake --build --preset debug --target format
cmake --build --preset debug --target format-check
cmake --build --preset debug
cmake --build --preset debug --target lint
ctest --preset debug --output-on-failure

# Release build, lint, tests, and debug-UI isolation
cmake --preset release && cmake --build --preset release && cmake --build --preset release --target lint && ctest --preset release --output-on-failure
```

- Headless/CI runs of SDL platform and inspector tests use `SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIO_DRIVER=dummy`.
- Always confirm `build/release/kellogg_inspector` is not produced and neither `build/debug/kellogg` nor `build/release/kellogg` contains Dear ImGui symbols.

## Platform Notes
- **macOS Retina / HiDPI (`SDL_Renderer` + Dear ImGui):** Preserve `SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y)` before rendering ImGui draw data, and use `DrawCallback_SetSamplerNearest` for crisp nearest-neighbor pixel art previews.
