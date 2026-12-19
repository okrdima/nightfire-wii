# Phase 0 Research: M1 — Engine Skeleton

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18 | **Input**: [spec.md](./spec.md), [plan.md](./plan.md), Constitution v1.0.1

All Technical Context fields were resolvable without external clarification: the
constitution, PRD, existing Makefile, and the installed devkitPro headers
(`/opt/devkitpro/libogc/include/wiiuse/{wpad,wiiuse}.h`,
`/opt/devkitpro/portlibs/wii/include/grrlib/`) fully determine the stack. This document
consolidates the resulting decisions (Decision / Rationale / Alternatives considered).

---

## D1. Host test harness: minimal zero-dependency C runner

**Decision**: A ~100-line hand-rolled harness in `tests/`: `test_harness.h` provides
`TEST_ASSERT_*` macros and per-test registration; `tests/test_main.c` runs every suite,
prints the number of tests executed, and exits 0 on success / nonzero on first failure
class. Built by `make test` with native `clang -std=c11` over `src/core/*.c + tests/*.c`
only. No external framework, no CMake.

**Rationale**: Constitution forbids runtime dependencies without amendment and requires
host tests to work without devkitPro. A zero-dep harness compiles in <1 s, keeps the
single-Makefile rule intact, and satisfies SC-001 (<10 s clean run). The spec's
acceptance scenarios (fuel clamp, test count reporting, exit code) are trivially
expressible as plain C assertions.

**Alternatives considered**:
- *Unity/CMock (vendored)*: adds third-party code and a vendor-update burden for asserts
  this project can express in 100 lines. Rejected.
- *CMake + CTest*: new build system fighting the existing devkitPro `wii_rules`
  Makefile; constitution mandates a single top-level Makefile. Rejected.
- *Shell-script test driver*: no structured pass/fail reporting or test counts. Rejected.

## D2. Core/platform boundary enforcement: build-time by construction + grep guard

**Decision**: Two layers. (1) The `test` target's clang invocation has **no** devkitpro
include paths (`-Isrc -Isrc/core` only), so any `#include <gccore.h>` / `<wiiuse/wpad.h>` /
`<grrlib.h>` in `src/core/` is a fatal "file not found" error — the boundary is enforced by
the compiler, matching FR-003's "host build MUST fail". (2) `make check-boundary` greps
`src/core/` for hardware-header includes and for `malloc|calloc|realloc|free` (constitution
determinism budget) and fails with a named diagnostic on any hit.

**Rationale**: Spec edge case requires "fail with a clear diagnostic, not silently degrade".
Layer 1 is unavoidable-by-construction; layer 2 gives a fast, explicit, reviewable signal
before a full compile and covers the no-heap rule.

**Alternatives considered**:
- *Compile-only enforcement*: sufficient but the diagnostic is a generic missing-header
  error; the grep guard makes the rule legible in CI/review. Kept as reinforcement, not
  replacement.
- *Preprocessor tripwire macros* (e.g. `#error` guards): can't catch system-header
  inclusion paths; strictly weaker than layer 1. Rejected.

## D3. Array size constants (spec explicitly delegates to the plan)

**Decision**: `MAX_PROPS = 64`, `MAX_PARTICLES = 128`, `MAX_VISIBLE = 32`,
`INPUT_HISTORY = 32` (spec/constitution-fixed). All `#define`d in core headers; no dynamic
allocation anywhere in core or the loop.

**Rationale**: 60×60 clearing with a 3-item carry limit needs far fewer than 64 scattered
props for M1–M3 density; 64 keeps `ElephantState` under ~1 KB. 128 sparks is a generous
ring pool for campfire bursts (M3) with room to wrap without visible truncation. 32 visible
entity IDs per frame covers M1 (player + fire + props in range) with headroom. 32-sample
input history ≈ 0.53 s at 60 Hz — enough for swing-gesture detection (M3) per PRD §3.

**Alternatives considered**: 256 props / 512 particles — larger safety margin but bloats
the fixed-size structs on a 24 MB-app-memory Wii with no M1–M3 need; sizes can be raised
later via a named constant (single-point change). Rejected for M1 scope discipline.

## D4. `BalanceConfig` default values (spec assumption: "fixed during planning")

**Decision** (single source of tunables; no magic numbers in logic — spec Key Entities):

| Field | Value | Notes |
|---|---|---|
| `tick_hz` | 60 | FR-006 / Constitution III |
| `fuel_start`, `fuel_min`, `fuel_max` | 100.0f, 0.0f, 100.0f | PRD §2 |
| `base_drain_per_sec` | 1.0f | PRD §2 drain formula base term |
| `difficulty_factor` | 0.05f | PRD §2: drain = base + session_time × factor |
| `carry_limit` | 3 | PRD §2 |
| `stoke_min`, `stoke_max` | 15.0f, 30.0f | PRD §2 (+15..+30 fuel) |
| `analog_deadzone` | 0.15f | PRD §3 / FR-007 |
| `player_speed_units_per_sec` | 8.0f | 60×60 world crossed in ~7.5 s (arcade feel) |
| `world_half_size` | 30.0f | 60×60 clearing centered at (0,0) |

M1 logic consumes only `tick_hz`, `analog_deadzone`, `player_speed_units_per_sec`,
`world_half_size`; the fuel/carry/stoke fields exist for M2–M3 with these defaults frozen
now so later milestones tune values, not struct layout.

**Rationale**: PRD fixes most numbers; the two engineering choices (speed, world half-size)
are derived from the PRD's 60×60 clearing and arcade genre. Freezing all defaults in one
header satisfies the "no magic numbers" entity requirement.

**Alternatives considered**: leaving M1-irrelevant fields as zero placeholders — rejected:
zeroed drain/carry defaults would silently misbehave the moment M2 logic lands; explicit
PRD values are strictly safer.

## D5. Player transform classification: Goldfish (new field on `GoldfishContext`)

**Decision**: Player position (XZ), yaw (IR aim rotation), and current aim point live in a
`PlayerTransform` sub-struct **inside `GoldfishContext`**. `ElephantState` gains no player
fields.

**Rationale**: Constitution I requires every new state be classified before it is written.
Player position mutates every tick, is never saved to `save.bin` (M5 saves only
`best_time_sec`), and is not a world invariant → Goldfish by definition. `GoldfishContext`
"provides" the four spec-mandated members; it is not restricted to *only* those, and M1
needs a home for per-session transient player state. This is the single most important
design call in the plan and is mirrored in `data-model.md`.

**Alternatives considered**:
- *A third `SessionState` struct*: violates the constitution's two-bucket rule and forces
  a new classification. Rejected.
- *Player transform in `ElephantState`*: would put never-persisted per-frame data in the
  persistent bucket — exactly the cross-contamination the constitution blocks. Rejected.

## D6. Fixed 60 Hz tick loop with clamped catch-up

**Decision**: Platform `main.c` loop: `VIDEO_WaitVSync()` paces frames; a fixed-step
accumulator runs `sim_tick()` (pure core function) zero-to-`MAX_CATCHUP_TICKS` (4) times
per frame; when the accumulator can't keep up, surplus time is dropped and
`FrameTelemetry.overrun_count` / `catchup_ticks` record it. Core never reads a clock; it
only sees "advance one tick" calls plus the `SimInput` sample.

**Rationale**: Spec edge case: "tick loop clamps catch-up work (no spiral of death) and
records overrun in `FrameTelemetry`". Constitution III: tick driven by tick counter, not
wall clock. The pure `sim_tick(state, ctx, input)` signature keeps the whole simulation
host-testable (harness calls it 3,600× with scripted inputs).

**Alternatives considered**:
- *One tick per vsync, no accumulator*: simplest, but a single slow frame silently drops a
  tick with no telemetry, and the spec explicitly asks for clamping + overrun recording.
  Rejected.
- *Variable timestep*: breaks determinism (Principle III). Rejected.

## D7. Input path: libogc WPAD (not raw wiiuse stack)

**Decision**: Use libogc's `wiiuse/wpad.h`: `WPAD_SetDataFormat(WPAD_CHAN_ALL,
WPAD_FMT_BTNS_ACC_IR)` once at boot; per frame `WPAD_ScanPads()` then read
`WPAD_Data(0)`: Nunchuk stick raw `exp.nunchuk.js.pos` (s16, nominal 0–1023, rest ≈512,
calibration in `js.center/min/max` when populated) normalized to [-1,1] **in the platform
layer**; IR via `ir.valid` + `ir.x/ir.y` (bounded coords). `WPAD_ButtonsHeld/Down` for
Home-exit. If `exp.type != WPAD_EXP_NUNCHUK` (no Nunchuk attached), emit zeroed move input
and keep ticking — no crash, no poll hang (spec edge case). **Deadzone is applied in core**
(`sim.c`), not platform, because it is a gameplay rule that must be host-testable.

**Rationale**: Verified against the installed headers: `WPADData` exposes `ir` (`ir_t` with
`valid/x/y/sx/sy/dot[4]`), `exp` (`expansion_t` union with `nunchuk.js`), and button
masks incl. `WPAD_NUNCHUK_BUTTON_C/Z`. The higher-level wiiuse stack (`wiimote_t`,
`joystick_t.ang/mag`) is for the Bluetooth-stack API and is not what libogc's `wpad.h`
populates per-scan; using `WPAD_Data()` directly is the standard homebrew path and keeps
the dependency list to what the constitution allows.

**Alternatives considered**:
- *wiiuse high-level API (`wiiuse_init/scan`)*: heavier event model, redundant with
  libogc's WPAD, and its joystick magnitude math would hide the raw samples the M5
  deadzone-tuning spec wants to own. Rejected.
- *Deadzone in platform*: untestable on host and duplicates the tunable outside
  `BalanceConfig`. Rejected (see D4/D5 rationale).

## D8. Determinism mechanics: seeded xorshift32, ordered float ops

**Decision**: Core RNG is xorshift32 seeded from `world_seed` (`src/core/rng.h`); libc
`rand()` and any wall-clock/`time()` use are banned in core (enforced by review +
`check-boundary` grep list extension in M2+ if needed). `session_time_sec` advances by
exactly one `1.0f/tick_hz` per tick in a fixed operation order. Host and target builds use
`-ffp-contract=off` so FMA contraction can't diverge results. Seeds 0 and `UINT32_MAX` are
valid (spec edge case): the RNG must not treat 0 as "unseeded" — `elephant_state_init`
applies a splitmix-style scramble so seed 0 still yields a non-degenerate stream.

**Rationale**: SC-003 demands bit-identical state after 3,600 ticks; identical binaries
with identical op order trivially satisfy this, and the scramble + no-uninitialized-memory
rules make it robust. xorshift32 is trivially deterministic, has no state-size ambiguity,
and is plenty for prop scattering (M3) — cryptographic quality is not needed.

**Alternatives considered**:
- *Fixed-point integer math everywhere*: strongest cross-toolchain determinism, but the
  PRD's fuel/float semantics (`100.0f` scale) and constitution's "float drift acceptable
  where balance config tolerates it" make plain ordered floats sufficient for M1. Rejected
  as over-engineering; revisit only if M5 hardware runs diverge from host.
- *LCG/splitmix64*: fine but no advantage over xorshift32 for this scale; xorshift keeps
  core code minimal. Rejected.

## D9. Rendering: GRRLIB 3D mode with primitive shapes (no model files)

**Decision**: Boot sequence in `src/platform/main.c`: `VIDEO_Init()` → `GRRLIB_Init()` →
`GRRLIB_3dMode(near, far, fov, texturemode=false, normalmode=false)` →
`GRRLIB_SetBackgroundColour(dark night blue)` → per frame: `GRRLIB_Camera3dSettings()`
(chase camera above/behind player), `GRRLIB_SetLightAmbient` + `GRRLIB_SetLightDiff(0, ...)`
(positioned at campfire origin so M2's fuel-driven lighting is a one-line change),
`GRRLIB_DrawTessPanel(60, 1, 60, 1, ...)` ground plane at y=0, `GRRLIB_ObjectView(px, 0.5,
pz, 0, yaw, 0, 1, 1, 1)` + `GRRLIB_DrawCube(1.0, filled, col)` for the player,
`GRRLIB_Render()`. All GRRLIB/GX/VIDEO calls stay in `src/platform/`.

**Rationale**: Verified against the installed `GRRLIB__lib.h`: `GRRLIB_3dMode`,
`GRRLIB_Camera3dSettings`, `GRRLIB_DrawCube(f32 size, bool filled, u32 col)`,
`GRRLIB_DrawTessPanel(w, wstep, h, hstep, filled, col)`, and the light setters all exist —
the M1 scene (spec: "60x60 ground plane and a player cube render at ~60 fps") needs no
custom vertex buffers, so the 32-byte-alignment/`DCFlushRange` rules are satisfied inside
GRRLIB and M1 adds no hand-rolled GPU buffers. `wstep/hstep=1` keeps the plane at 2 quads.

**Alternatives considered**:
- *Hand-rolled GX vertex pipeline*: more control (needed maybe M4 shadows) but violates
  M1 scope discipline and re-implements what GRRLIB primitives give free. Rejected.
- *Loading a `.bin` model via `GRRLIB_ModelDataLoad`*: adds an asset build step (Blender
  export or ptx2bin) for a cube. Rejected; primitives are code, assets are pipeline.

## D10. Makefile restructure: host targets without DEVKITPPC

**Decision**: Restructure the existing top-level Makefile into a goal dispatcher: the
current `DEVKITPPC` check, `wii_rules` include, and recursive `.dol` build run **only** for
the `all` goal; new phony goals `test` (clang host build → `build/host/nightfire_host_tests`
→ execute) and `check-boundary` (grep guards from D2) plus `clean` work with devkitPro
absent. `SOURCES`/`LIBS`/output paths unchanged, so the existing `build/nightfire_wii.dol`
flow is preserved. `make clean` removes both `build/` trees.

**Rationale**: FR-002/Constitution: "host tests must not require devkitPro", but the
current Makefile hard-errors at parse time when `DEVKITPPC` is unset — that guard must move
inside the Wii branch. The recursive `wii_rules` structure is kept as-is to avoid touching
the verified `.dol` build (Constitution V: no regression of verified behavior).

**Alternatives considered**:
- *Second `Makefile.host`*: splits the "single top-level Makefile" constitution rule
  across files. Rejected.
- *CMake for host only*: same objection as D1. Rejected.

## D11. Repository layout changes

**Decision**: Move `src/main.c` → `src/platform/main.c` (rewritten per D6/D9); delete the
old 2D placeholder. Core headers own all shared data-contract types (`SimInput`,
`BalanceConfig`, state structs). `tests/` stays flat (single harness, <6 files in M1).
`compile_flags.txt` unchanged (IDE-only, PPC target). The existing Makefile's
`SOURCES := src src/core src/platform` wildcard picks up the moved file automatically.

**Rationale**: The placeholder `src/main.c` includes all three banned hardware headers at
repo root — leaving it would confuse the boundary story and it is superseded by the
platform entry point. Moving (not deleting outright) preserves the boot-loop knowledge
(GRLIB_Init/Render/Exit ordering) in the file that will own it.

**Alternatives considered**: keeping `src/main.c` as a thin `platform_main()` caller —
one more file for zero value; the Makefile already compiles `src/platform/`. Rejected.

---

## Resolved unknowns checklist

| Technical Context field | Resolution |
|---|---|
| Test framework choice | D1 (zero-dep harness) |
| Boundary enforcement mechanism | D2 (build + grep guard) |
| `MAX_PROPS`/`MAX_PARTICLES`/`MAX_VISIBLE` sizes | D3 (64/128/32) |
| `BalanceConfig` defaults | D4 (frozen table) |
| Player state home (spec gap) | D5 (Goldfish `PlayerTransform`) |
| Tick loop / catch-up design | D6 (accumulator, clamp 4, telemetry) |
| Exact WPAD/Nunchuk/IR API | D7 (verified against installed headers) |
| Determinism mechanics | D8 (xorshift32 + seed scramble + `-ffp-contract=off`) |
| GRRLIB 3D API surface | D9 (verified against installed headers) |
| Makefile host-target conflict | D10 (goal dispatcher) |

No NEEDS CLARIFICATION items remain.