# Quickstart: M2 — Campfire & HUD Validation Guide

**Feature**: `002-campfire-hud` | **Date**: 2026-12-19

Validates M2 **once implemented**. No implementation code here — only the commands and
observations that prove each spec requirement. Run from the repository root.

## Prerequisites

| Need | Check | Used by |
|---|---|---|
| Xcode command line tools (clang) | `clang --version` | V2, V3, V6 |
| devkitPro + devkitPPC (`/opt/devkitpro`) | `echo $DEVKITPPC` | V1, V4, V5 |
| Dolphin emulator | `open -a Dolphin build/nightfire_wii.dol` | V4, V5 |

Host validation needs **only** clang.

---

## V1. Wii binary still builds (regression guard)

```sh
make clean && make all
```

**Expected**: exit 0, zero warnings, `build/nightfire_wii.dol` exists.

## V2. Host suite is green (FR-014, SC-008)

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

**Expected**: compiles `src/core/*.c` + `tests/*.c` with native clang; prints the test
count; exit 0 in well under 10 s. The new suites must be listed in the run:
fuel decay, campfire light, HUD formatting (in addition to the M1 suites).

## V3. Boundary still holds (Constitution II)

```sh
make check-boundary
```

**Expected**: `check-boundary: PASS (3/3 guards)`. Additionally, confirm no `stdio.h`
crept into core:

```sh
grep -rn "stdio.h" src/core/ || echo "core: no stdio (expected)"
```

## V4. HUD on Dolphin (FR-012, SC-007)

```sh
make all && open -a Dolphin build/nightfire_wii.dol
```

**Expected**, over a full drain (~46 s with the default config):

- Three text lines are visible: `NN / 100` (top-left), `MM:SS`, and `Best: --:--`.
- Fuel counts down; the timer counts up; no flicker, no garbage glyphs, no stutter.
- The slash and colon render correctly. If the system font failed to initialise, the
  fallback bar appears instead of text and the Gecko log records the failure — this is a
  **blocking defect for FR-012**, not an accepted state (research D5).

## V5. Light tracks fuel (FR-011, SC-007)

Temporarily raise the drain in a scratch build (revert after):

```sh
# edit src/core/balance_config.c: base_drain_per_sec -> 8.0f
make all && open -a Dolphin build/nightfire_wii.dol
```

**Expected**: the campfire's warm light starts wide and bright, shrinks and dims in step
with the fuel readout, and at `0 / 100` the fire contributes nothing — only the cool
ambient remains, and the ground/player are still visible (not a black screen).

## V6. Decay math is pinned by host tests (FR-008/009/010, SC-005/006)

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

**Expected**: the fuel-decay suite asserts, and passes:

- 600 ticks ⇒ `87.50417 ± 1e-4` (US1 scenario 1).
- Fuel reaches exactly `0.0f` and never goes negative; stays `<= fuel_max` when seeded
  above it.
- `session_time_sec` equals `3,600 × SIM_DT_SEC` after 3,600 ticks.
- Two identical 3,600-tick runs are `memcmp`-identical.
- First-zero tick matches the closed-form recurrence within ±1 tick.

## V7. HUD strings are pinned by host tests (FR-012)

**Expected** from the HUD suite:

| Input | Expected string |
|---|---|
| fuel `100.0` | `100 / 100` |
| fuel `87.504` | `87 / 100` |
| fuel `0.0` | `0 / 100` |
| time `0.0` | `00:00` |
| time `59.99` | `00:59` |
| time `3599.0` | `59:59` |
| time `6000.0` | `99:59` |
| best `0.0` | `Best: --:--` |
| best `92.4` | `Best: 01:32` |

Every string is NUL-terminated and no buffer is written past its declared capacity.

## V8. EGM classification review (Constitution I — inspection)

- [ ] `CampfireLight` exists only in `GoldfishContext` and is recomputed each tick.
- [ ] `ElephantState` layout is unchanged from M1; `best_time_sec` has no writer in M2.
- [ ] `HudSnapshot` is a stack local in the render path, never stored in either state.
- [ ] `hud_snapshot_build()` and `campfire_light_from_fuel()` are pure (no globals, no
      I/O, no allocation).

---

## M2 Implementation Evidence (recorded 2026-12-19, T016)

**Host measurements (default `BalanceConfig`, clang `-ffp-contract=off`):**

| tick | `campfire_fuel` | `session_time_sec` |
|---|---|---|
| 1 | 99.98332977 | 0.01666667 |
| 600 | 87.50415802 | 10.00001907 |
| 2780 | 0.01697780 | 46.33279800 |
| 2781 | 0.00000000 | 46.34946442 |
| 3600 | 0.00000000 | 59.99925613 |

- 600 ticks: `87.50415802`, within `1e-4` of the pinned `87.50417` (V6).
- First-zero tick: **2781**; closed-form root **2780.30** (within ±1, SC-005).
- `session_time_sec` after 3,600 ticks: `59.99925613` (float accumulation of 3,600 ×
  `SIM_DT_SEC`; matches `3600 × SIM_DT_SEC` within `1e-3`).
- Host suite: **54 tests, 0 failed**; `make check-boundary` → PASS (3/3 guards);
  `grep -rn "stdio" src/core/` → no match.

**V4/V5 Dolphin observations (Dolphin 2609b, 832×480 frames):**

- V4 (default config, 384 frames / ~17 s): HUD lines render top-left in the warm
  parchment colour as `NN / 100`, `MM:SS`, `Best: --:--`; observed `93 / 100` `00:05`
  → `81 / 100` `00:13` → `75 / 100` `00:16`. Fuel falls, timer rises, slash/colon/
  dash glyphs all render; no flicker or garbage.
- V5 (scratch `base_drain_per_sec = 8.0f`, reverted): `86 / 100` `00:01` wide bright
  halo → `53 / 100` `00:05` smaller/dimmer → `11 / 100` `00:10` faint glow →
  `0 / 100` `00:13` fire extinguished, ambient only, player cube still visible
  (not a black screen). Restored default build re-checked (`95 / 100` `00:03`, halo
  tracking the bar).
- **T015 font spike outcome:** `GRRLIB_InitSystemFont()` returns `0` under Dolphin;
  `GRRLIB_PrintfSystemFont()` renders all three lines correctly. The TTF fallback
  (`GRRLIB_LoadTTF` + `GRRLIB_PrintfTTF`) was therefore **not** needed; the primitive
  fuel bar in `platform_render.c` remains only as the defensive degraded path.
- GX FIFO: no corruption/`Unknown Opcode` symptoms across ~450 dumped frames of 3D +
  2D overlay (`normalmode = true` retained). Note: this Dolphin build left
  `Logs/dolphin.log` empty even with `MASTER`/`Video` logging enabled, so absence of
  FIFO errors is evidenced by clean frame output rather than log lines.

