# BANGERSnMASHED for CachyOS PS4Linux — Design

**Date:** 2026-11-20
**Status:** active — Chris said to skip further questions and install straight to the CachyOS desktop
**Source project:** `/media/chris/Storage/Projects/Tools/ps4-mashup` (PS4 build, `Mashup/main.c`)

## Revision 2026-11-20 — grounded in existing work

A builder check found that this document's original assumptions were wrong in five
places, and an uncommitted Linux port already exists in the repo (vendored SDL2
2.30.10 in `deps/`, `Mashup/linux_stubs.[ch]`, `build-linux.sh`, a built binary,
and PS4 crash fixes in `Mashup/main.c`). **That work is the base.** The original
"separate `desktop/` tree" call is withdrawn — the existing port uses
`#ifdef BNM_LINUX` in the one source file, and that stays.

Calls made after the builder check, stated so they can be rejected:

1. **Gamepad path preserved byte-for-byte.** The existing Linux stub's quirks
   stay: Share is the `SDL_JOYBUTTONDOWN` button-8 event, and L2/R2 come from
   analogue axes above a threshold. Keyboard injects equivalent bits into the
   same `OrbisPadData` struct; no control logic is rewritten.
2. **SDL2 bundled, not installed.** CachyOS may not have libsdl2, and I will not
   use sudo/pacman. The install folder carries `lib/libSDL2-2.0.so.0` with a
   relative `$ORIGIN/lib` RUNPATH and a launch script. The binary's current
   absolute RUNPATH to this PC would otherwise fail on the console.
3. **Paths split.** Crash log → `$XDG_DATA_HOME/BANGERSnMASHED` (always
   writable). Tracks and `BangersMashedUp/` recordings → the first existing
   detected track root. The empty-state hint names that detected track root.
4. **Fonts are required, not optional.** They ship with the app; missing fonts
   is a clear fatal error, not a silent textless UI.
5. **Keyboard map completed** (below) with coarse/fine faders and rename keys
   resolved, and the on-screen legend matching it exactly.
6. **Mode routing:** gamepad wins whenever any gamepad input is active beyond
   its deadzone; keyboard applies otherwise. The switching press is consumed,
   not also acted on.

## Intent and why

BANGERSnMASHED is currently an OpenOrbis PKG that has never successfully run on
Chris's jailbroken PS4. He is now booting the same physical console into
CachyOS Linux, where a normal SDL2 desktop app can run without GoldHEN, without
the OpenOrbis toolchain, and without the PS4's broken input path blocking use.
The goal is the same two-lane mashup mixer — instrumental, acapella, drum lane,
crossfader, waveform scrubbing, cue points, recording — as a desktop executable
on that console, reading the same track library.

## Goals

- A native Linux SDL2 executable, built on this PC and copied to the CachyOS box
  as a folder (binary + assets). No installer, no sudo, no package manager
  changes made by the agent.
- Faithful copy of the current UI, splash, audio engine, mixer, waveforms,
  crossfader, cue points and WAV recording.
- Two input paths, switchable at runtime:
  - **DS4 path** — the existing mandatory control scheme, translated 1:1 into
    SDL gamepad events. No button changes, no additions, no removals.
  - **Keyboard path** — a separate, conventional WASD-style layout with its own
    on-screen legend. Used as a fallback while the PS4Linux USB input issue is
    unresolved.
- Track discovery from the exFAT `PS4DATA/BANGERSnMASHED` folder, with the same
  three subfolders the PS4 build uses: `Instrumentals`, `Acapellas`, `Drums`.

## Non-goals

- Changing the PS4 PKG build, its source, or its control scheme.
- Cross-compiling, installing packages on the console, or editing system files.
- Torrent/network sources, new decoders, new audio engine, new UI toolkit.
- OGG decoding (the PS4 build scans `.ogg` but has no decoder; preserved as-is).
- A second control scheme on the DS4 path.

## Anti-goals (what would make this a failure)

- Any diff to `Mashup/main.c` or the PS4 build that changes pad behaviour.
- A keyboard layout that silently diverges from the on-screen legend.
- Assuming `/run/media/user/PS4DATA` without auto-detection — the mount point on
  CachyOS is a guess and must be discovered at runtime.

## Constraints

- C99, SDL2 only. The existing code already uses SDL2 for video and audio; keep
  the software framebuffer and immediate-mode draw helpers (`rect`, `rrect`,
  `text`, `fader`, `px`, `line`, `circle`) exactly as they are.
- No new third-party dependencies. Fonts (Inter) and the splash MP3 are already
  in `assets/` and copied with the app.
- Local git only in this repo. Commit after each working step. Never push.
- Never claim it runs on the console until Chris runs it there.

## Decisions (made in conversation)

| Decision | Value |
|---|---|
| Where tracks live | `PS4DATA/BANGERSnMASHED` on the exFAT drive; runtime auto-detect + env override |
| Input | Both, switchable: DS4 primary (1:1), keyboard fallback |
| Keyboard style | Separate WASD-style layout, with its own legend |
| Delivery | Build here, then install straight onto the CachyOS desktop (no sudo/pacman) |
| Window | Windowed 1920×1080, fullscreen toggle |
| Scope | Existing Linux port completed; DS4 scheme untouched, keyboard added |
| Source layout | One source file with `#ifdef BNM_LINUX`; the existing port's approach |

## The build (as decided / as my calls)

### Source layout

- `Mashup/main.c` — the single source for both builds; all Linux changes are
  inside `#ifdef BNM_LINUX` so the PS4 PKG path is unchanged.
- `Mashup/linux_stubs.c/.h` — Linux-only SDL gamepad + keyboard → `OrbisPadData`
  shim and system-call stubs. Not linked into the PS4 build.
- `build-linux.sh` — builds `build-linux/bangersnmashed` against the vendored
  SDL2 in `deps/sdl2-install`.
- `dist/BANGERSnMASHED/` — the install folder: binary, `assets/`, `lib/`,
  launch script, README. This is what gets copied to the CachyOS desktop.

The existing uncommitted port (v0.25 crash fixes + Linux stubs + vendored SDL2)
is kept intact; this work completes it rather than replacing it.

### Platform swaps (the only code changes)

1. Remove `<orbis/...>` includes; remove `scePadOpen`/`scePadReadState`,
   `scePadSetLightBar`, `scePadSetVibration`, `sceSystemServiceLoadExec`.
2. Replace the `OrbisPadData pd` block with an SDL gamepad snapshot
   (`SDL_GameControllerGetButton` / `SDL_GameControllerGetAxis`) and a keyboard
   snapshot (`SDL_GetKeyboardState`), merged into a neutral `InputState` struct
   with the same field names the existing logic reads (`buttons`, `leftStick`,
   `rightStick`). The existing control logic then needs no edits.
3. `ASSETS "/app0/assets/"` → path relative to the executable
   (`assets/`), with an env override `BNM_ASSETS`.
4. `BNM_DATA_ROOT "/data/BANGERSnMASHED"` →
   `$XDG_DATA_HOME/BANGERSnMASHED` or `~/.local/share/BANGERSnMASHED`.
5. Track search order: `BNM_TRACKS` env → `PS4DATA/BANGERSnMASHED` auto-detected
   under `/run/media/*/`, `/media/*/`, `~/`, `./` → the existing
   `/mnt/usb0|1/BANGERSnMASHED` and `/data/BANGERSnMASHED` paths. First existing
   root wins; all are still scanned so a USB stick and internal storage can
   coexist (same as the PS4 build).
6. Recording output: `<track root>/BangersMashedUp/`, created if missing — fixes
   the PS4 build's known gap where that folder is never created.
7. Exit: `SDL_Quit()` + `return 0`, no SELF load-exec.
8. Splash: any key skips it. Timing and content otherwise unchanged.

### Keyboard layout (separate scheme, with legend)

| Key | Action (mirrors the DS4 action, not the DS4 name) |
|---|---|
| `W S` | Browser: previous / next track in the focused column |
| `A D` | Browser: move focus left / right between columns |
| `1` / `2` | Mixer: pause instrumental / pause acapella (D-pad Left/Right on DS4) |
| `↑` / `↓` | Crossfader coarse (D-pad Up/Down on DS4) |
| `[` / `]` | Crossfader fine (left stick on DS4) |
| `Enter` | Cross — select / load / play-pause both |
| `Esc` | Circle — back / cancel / close browser |
| `T` | Triangle — rename track |
| `X` | Square — backspace while renaming |
| `U` / `J` | Rename: previous / next character |
| `H` / `L` | Rename: move cursor left / right |
| `Tab` | Options — open/close browser, save rename |
| `Q` / `E` | L1 / R1 — sync |
| `Z` / `C` | L2 / R2 — jump to cue / set cue |
| `R` | Share — record toggle |
| `F11` | Fullscreen toggle (desktop-only addition) |
| `any key` | Skip splash |

The DS4 scheme is unaffected. Pressing a DS4 button while in keyboard mode
switches back to the DS4 path; pressing a mapped keyboard key switches to the
keyboard path. The legend is drawn in the browser and mixer headers.

### Track and asset discovery

- The exFAT `PS4DATA` mount is not present on this PC, so its CachyOS path is
  discovered at runtime, not hardcoded.
- Missing fonts or splash MP3 degrade gracefully (the PS4 build already returns
  early from `fonts_init()` and falls back to silence).
- A completely empty library shows the browser empty-state added in the UI pass
  (`No acapellas` / `Copy files to …`), not a blank screen.

## Testing

| Layer | How | Where |
|---|---|---|
| Build | `make -C desktop` | this PC |
| Smoke | Run with no tracks: empty state, no crash | this PC |
| Audio | Load a bundled test WAV and a WAV from `PS4DATA`, record a WAV | this PC |
| Input | Simulate keyboard events; verify legend matches behaviour | this PC |
| DS4 | Plug an SDL-compatible controller in here; verify 1:1 mapping | this PC if one is available |
| Whole app | Copy folder to CachyOS, launch from desktop | Chris, on the console |

`make sim`-style checks are not applicable — the desktop build *is* the native
executable, so it is tested directly.

## Definition of done

`make -C desktop` succeeds here; the binary runs on this PC with no crash,
shows the empty state with no tracks, loads WAV/MP3 from a folder, plays, records
a WAV into `BangersMashedUp/`, and the keyboard legend matches every mapped key.
A folder is handed to Chris with the binary, assets, README and a one-line
launch command. Hardware verification on the CachyOS PS4 remains his step and is
recorded as untested until he reports back.
