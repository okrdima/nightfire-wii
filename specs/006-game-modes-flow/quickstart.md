# Quickstart & Validation Guide: M6 — Game Modes & Flow

**Feature**: `specs/006-game-modes-flow`
**Date**: 2026-12-22
**Status**: Planned (implementation not yet merged; commands below are the
acceptance workflow for the implementation)

## Prerequisites

- **Host tests**: macOS Xcode command line tools (`clang`, `make`). No
  devkitPro required.
- **Wii build & deploy**: `devkitPro` (`DEVKITPRO=/opt/devkitpro`,
  `DEVKITPPC=/opt/devkitpro/devkitPPC`), `wiiload` (under
  `$DEVKITPRO/tools/bin/wiiload`), and either a real Nintendo Wii running
  Homebrew Channel or Dolphin emulator.

## V1. Host Unit Tests & Boundary Guards

```sh
env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary
```

**Expected**:
- All M1–M5 suites plus the new M6 suite
  (`tests/test_m6_game_modes_flow.c`) pass with 0 failures and 0 assertion
  failures.
- `check-boundary: PASS (3/3 guards)` (no hardware headers in `src/core/`, no
  heap calls in `src/core/` or `src/platform/`, no nondeterministic calls in
  `src/core/`).
- Completes in under 10 seconds (SC-028).

M6 host coverage (FR-036…FR-047):
- Survival preset equals `balance_config_default()` (all pre-M6 fields keep M5
  values; new control tunables at defaults); Chill has half drain and zero
  enemies; Hardcore has higher drain, 8 enemies, and faster approach rates;
  mode metadata is non-null and distinct.
- Boot `game_flow_init()` enters ModeSelect with Survival highlighted;
  UP/DOWN wrap and A starts the selected mode.
- Session start/restart/change-mode resets session state (time, fuel, props,
  enemies, carried wood, sparks, cooldowns, input history) while preserving
  `world_seed` and `best_times[]`.
- Pause freezes all simulation state and emits no new audio cues; Resume
  restores the exact pre-pause state; `+`/`Home` toggles pause; Exit sets
  `exit_requested`.
- Game over triggers at `fuel <= fuel_min`, sets `session_over`, freezes the
  session, computes `new_record` by strict per-mode improvement, and
  Retry/Change Mode work.
- Save v2 wire layout (`"NFW2"`, version 2, 3 LE floats, CRC over `0..19`),
  round-trip, invalid values/CRC/magic/version/size; v1 legacy decode loads
  as Survival; per-mode commit is strict and independent; `ElephantState`
  isolation.
- HUD `Best: MM:SS` / `Best: --:--` uses the active mode; record formatter
  covers placeholder and 99:59 clamp.
- Dash/repel on `B` and `Z`: direction from stick or yaw, distance/clamp,
  cooldown ticks/no queue, inclusive radius, radial push, outside/dead
  enemies untouched.
- Swing rising-edge detection from accel history: threshold, noise
  rejection, debounce, one action when `A` and swing coincide, ignored while
  paused/game-over.
- Chill suppresses enemy hiss while pickup/stoke/fire-out cues still work.

## V2. Wii Build & `wiiload` Deployment

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITPPC=/opt/devkitpro/devkitPPC
export PATH="$DEVKITPRO/tools/bin:$PATH"
make clean && make all
```

**Expected**: `build/nightfire_wii.dol` and `build/nightfire_wii.elf` build
with 0 warnings.

Deploy to a real Wii via Homebrew Channel:

```sh
export WIILOAD=tcp:<WII_IP>
wiiload build/nightfire_wii.dol
```

Or boot in Dolphin for a secondary check:

```sh
open -a Dolphin build/nightfire_wii.dol
# or: dolphin-emu -b -e build/nightfire_wii.dol
```

**Expected**: boot reaches the mode-select screen (not an automatic session)
with Survival highlighted.

## V3. Mode & Flow Manual Checks (Wii/Dolphin)

1. **Mode select**: D-pad Up/Down moves through Survival → Chill → Hardcore
   and wraps; each entry shows its description and best record (`--:--` when
   none). A starts the highlighted mode.
2. **Survival**: fuel drains and enemies behave exactly as M5; HUD shows
   `Best: MM:SS` for Survival.
3. **Chill**: no shadow enemies appear and no enemy hiss plays; fuel drains
   noticeably slower; gathering, carrying, stoking, sparks, pickup/stoke
   sounds, and fire-out all work; game over still occurs at 0 fuel.
4. **Hardcore**: fuel drains faster and more/faster enemies spawn; controls
   and gathering/stoking still work.
5. **Pause**: during play press `+` or `Home`; verify the scene freezes
   (timer, fuel, enemies, sparks, cooldowns, audio cues stop). Resume returns
   to the exact state. Pressing `+`/`Home` again resumes.
6. **Restart**: pause → Restart starts a fresh session in the same mode with
   full fuel, timer 0, respawned props/enemies, cleared carried wood/sparks,
   while best records are preserved.
7. **Change Mode**: pause → Change Mode and game over → Change Mode both
   return to mode select.
8. **Game over**: let fuel reach 0; verify simulation freezes and the screen
   shows final time, mode name, mode best, `NEW RECORD!` when applicable, and
   Retry / Change Mode. Retry starts a fresh session in the same mode.
9. **Exit**: pause → Exit returns cleanly to the Homebrew Channel/Wii menu
   (or closes the emulator) without a crash. Pressing Home during gameplay
   must not quit directly.
10. **Controls**: `B` or Nunchuk `Z` dashes in stick/facing direction and
    pushes nearby enemies outward; repeated presses during cooldown do
    nothing. A deliberate Wiimote swing triggers pickup/stoke once; small
    motion does not; `A` still works.

## V4. Per-Mode Persistence & Legacy Migration

1. **Independent records**: delete `sd:/apps/nightfire_wii/save.bin` if
   present. Set a Survival record, let fuel reach 0, exit cleanly. Reboot:
   mode select shows the Survival record; Chill/Hardcore show `--:--`.
2. Set a Chill record and reboot: both Survival and Chill records persist and
   are independent; set Hardcore and verify all three.
3. **Non-overwrite**: end a mode's session with a worse/equal time; confirm
   that mode's record is unchanged.
4. **Legacy v1**: place an existing 16-byte M5 `"NFW1"` save (version 1) at
   `sd:/apps/nightfire_wii/save.bin`. Boot: Survival shows that best time,
   Chill/Hardcore show `--:--`. Ending any session (even without a new
   record) rewrites the file as 24-byte v2 (`"NFW2"`, version 2), preserving
   Survival and the other records.
5. **Corruption/future/missing**: flip a byte in `save.bin`, replace the magic,
   set a future version, or remove the SD card. Boot still reaches mode
   select with `--:--` placeholders, no crash, and no error spam. A new
   record still updates in RAM for the current session.
6. **Byte check**: a v2 save is exactly 24 bytes; `xxd` starts with
   `4e46 5732 0200 0000` and ends with the CRC-32 LE over bytes `0..19`.

## V5. Audio & Pause Checks

- Pause/game-over/menus: looping fire/ambience beds mute; no new pickup/stoke/
  hiss cues fire.
- Game over transition: the one-shot fire-out cue still plays once.
- Chill: no enemy hiss cues; pickup/stoke/fire-out remain audible.
- Resume: fire/ambience beds restore at the pre-pause intensities.

## V6. Real-Wii Hardware Sign-Off Checklist (Pending)

Run on a physical Wii + Nunchuk after deploying `build/nightfire_wii.dol`:

- [ ] `wiiload` transfer and boot reaches the mode-select screen with no
      platform errors.
- [ ] All three modes start, differ measurably, and return through pause/
      game-over flows.
- [ ] Per-mode records survive a full power cycle independently; v1 legacy
      save migrates to Survival; corrupt/missing/future saves degrade
      gracefully.
- [ ] `B`/`Z` dash/repel and Wiimote swing interact feel responsive on real
      hardware; `A` still works.
- [ ] Pause freezes simulation and audio; Resume is exact; Exit returns to
      Homebrew Channel.
- [ ] Confirm `aesnd` playback and the earlier Dolphin `.bss`-store/GX
      regression status on real hardware (see `PROGRESS.md`).

---

## Verification Evidence

Implementation status (2026-12-22):

- Host tests: `env -u DEVKITPPC -u DEVKITPRO make test` → **152 tests run,
  0 failed, 0 assertion failures** (M1–M5 suites plus the new
  `tests/test_m6_game_modes_flow.c` suite).
- Boundary guards: `make check-boundary` → **PASS (3/3 guards)**.
- Wii build: `make all` → `build/nightfire_wii.elf` / `.dol` built cleanly.
- Hardware/Dolphin manual checks V2–V5 remain pending on a host with Dolphin
  or a physical Wii + Nunchuk (record save byte dump and v1 migration result
  there).
