# AGENTS.md

Guidance for agents working on this repository — a clean C++23 / SDL3 reimplementation of *Tony & Friends in Kellogg's Land* (1994 German MS-DOS).

## Original Data & Specs
- Always load game data directly from the original floppy files (`PCKELL.SET`, `SETUP.EXE`, `READ.ME`, `KELLOGG.INI`) kept **outside** this repository (e.g. `../original/`, `--data`, or `-DKELLOGG_ORIGINAL_DIR=...`). Never extract, convert, or commit binary assets or bulk original prose (such as the 63 Chocos dialogs in `START.EXE`) into git; short UI/menu strings (e.g., menu items, banners, headers) may be checked into `src/game/game_strings` when they improve readability.
- Consult the reverse-engineering specs (`01`–`08`, in the GitHub Wiki or local `../docs/`) before implementing formats, palettes, rendering, audio, menus, or gameplay.
- When discovering gameplay-affecting bugs or engine workarounds in the original `START.EXE`, make the user aware and offer to fix them cleanly while recording the original behavior briefly in `QUIRKS.md`.

## Architecture & Layer Boundaries
Keep library dependencies strictly layered without cross-layer leakage:

- `src/engine/`: Pure rendering and timing primitives. No assets, SDL3, or ImGui.
- `src/assets/`: Archive unpacking, decoders, asset types, and loaders. No rendering, SDL3, or ImGui.
- `src/audio/`: SDL-free TFMX synthesizer and audio catalog (`libtfmxaudiodecoder` hidden behind PIMPL).
- `src/presentation/`: Software rendering onto `engine`. No archive/loader headers, SDL3, or ImGui.
- `src/world/`: SDL- and presentation-free 70 Hz gameplay simulation (tile collision, kinematics, player FSM, moving platforms, actors). Depends only on `assets` + `engine`.
- `src/game/`: SDL-free 70 Hz game state machine and screens. No platform, app, tools, SDL3, or ImGui.
- `src/platform/`: Thin SDL3 shell (window, renderer, audio output, input). Depends only on `engine` + SDL3.
- `src/main.cc`: Composition root wiring everything into the `kellogg` binary. Strictly zero ImGui, debug UI, or synthetic demos.
- `src/tools/inspector/`: Standalone debug-only asset inspector (`Release`-excluded) that reuses the shared libraries instead of duplicating decoding or rendering.

## Dependencies & Style
- **Build & Deps:** C++23, CMake + Ninja presets (`headless`, `debug`, `sanitize`, `tsan`, `release`), SHA-pinned `FetchContent` dependencies. Hide third-party C/platform headers behind PIMPL in public headers.
- **Checks:** Keep builds warning-free and passing `.clang-format` and `.clang-tidy`. Avoid magic numbers in `src/` and leave an empty line after logical blocks (`if`, `for`, `while`, `switch`).
- **Real-Time Audio:** Audio callback paths must stay `noexcept` with zero heap allocations. Destroy `AudioOutput` before destroying the synthesizer or calling `SDL_Quit()`.

## Verification
Before committing, run the CMake presets (`headless`, `debug` with `format-check` and `lint`, and `release` with `lint`). Confirm `kellogg_inspector` is not built in `release` and the `kellogg` binary contains no Dear ImGui symbols.

## Pull Requests
- Write PR descriptions in ~80% ASD-STE100 (Simplified Technical English): short, active, plain sentences with one line per change.
- Keep descriptions easy for humans to understand; include technical details only when required.

## Platform Notes
- **macOS Retina / HiDPI:** Preserve `SDL_SetRenderScale` for ImGui framebuffer scaling and nearest-neighbor sampling for pixel-art previews.
