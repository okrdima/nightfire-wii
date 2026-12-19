# Phase 0 Research: M2 — Campfire & HUD

**Feature**: `002-campfire-hud` | **Date**: 2026-12-19 | **Input**: [spec.md](./spec.md), [plan.md](./plan.md), Constitution v1.0.1

No Technical Context field required external clarification. The open questions were
implementation-level discretisation and formatting choices that the spec explicitly
delegates to the plan ("the plan may refine discretization but must pin one rule with a
host test", "the plan picks one and the host test pins it"). Each decision below is
recorded as Decision / Rationale / Alternatives considered.

---

## D1. Fuel decay discretisation: explicit Euler on the pre-increment session time

**Decision**: `elephant_state_tick()` performs, in this exact order:

```c
const f32 drain = cfg->base_drain_per_sec
                + es->session_time_sec * cfg->difficulty_factor;
es->campfire_fuel = clamp(es->campfire_fuel - drain * SIM_DT_SEC,
                          cfg->fuel_min, cfg->fuel_max);
es->session_time_sec += SIM_DT_SEC;
```

The drain term uses `session_time_sec` **as of the beginning of the tick** (before the
increment). `SIM_DT_SEC` is `1.0f / 60.0f` from `balance_config.h`.

**Rationale**: FR-008 mandates `base_drain + session_time_sec × difficulty_factor`
integrated over the fixed step; the spec's Assumptions section names exactly this
recurrence. Reading time before incrementing makes tick 0 decay at exactly
`base_drain_per_sec`, keeps the host reference a clean finite sum
`fuel(n) = fuel_start − Σ_{i=0}^{n−1} (base + i·dt·difficulty)·dt`, and avoids an
off-by-one-step ambiguity between the two implementations. The closed form
`fuel(n) = fuel_start − n·dt·base − difficulty·dt²·n(n−1)/2` is what the host test
computes in `double` and compares within `1e-4f`.

**Alternatives considered**:
- *Integrate with post-increment time*: shifts every sample by one step; equally
  deterministic but makes tick 0 decay at `base + dt·difficulty`, contradicting the
  natural reading of the spec formula. Rejected.
- *Closed-form continuous integral per tick* (`base·dt + difficulty·(t·dt + dt²/2)`):
  matches the continuous solution more closely but adds a half-step term that is easy to
  get wrong and impossible to observe on hardware. Rejected for simplicity.
- *Accumulate in `double` inside core*: the Wii FPU is single-precision and the EGM
  contract is `f32`; introducing `double` would make host and target diverge. Rejected.

**Pinned reference values** (default `BalanceConfig`: `base = 1.0`, `difficulty = 0.05`,
`fuel_start = 100`):

| Ticks | Time | Expected fuel | Note |
|---|---|---|---|
| 1 | 1/60 s | `99.98333` | first step decays exactly `base·dt` |
| 600 | 10 s | `87.50417` | US1 acceptance scenario 1 |
| 3,600 | 60 s | `~17.0` | timer + decay combined test |
| first zero | ≈2,780 ticks | `0.0` | SC-005 (predicted by the same recurrence) |

## D2. Clamp policy: clamp both ends, clamp after every decay step

**Decision**: after the subtraction, clamp to `[fuel_min, fuel_max]` (0…100) before the
timer increment. A value that would go negative becomes exactly `0.0f` in that tick.

**Rationale**: FR-009 requires negative fuel to be unrepresentable after any update; the
upper clamp costs nothing now and protects M3 stoking from overshoot without a second
rule. Clamping inside the tick (not in the platform) keeps the invariant true for every
consumer, including host tests that inspect the struct.

**Alternatives considered**: clamping only in the HUD/light mapping — would let
`ElephantState` hold out-of-range values, violating FR-009's "at all times". Rejected.

## D3. Fuel → light mapping: linear, tunables in `BalanceConfig`, result in `GoldfishContext`

**Decision**: new pure function

```c
typedef struct CampfireLight { f32 radius; f32 intensity; } CampfireLight;
CampfireLight campfire_light_from_fuel(f32 fuel, const BalanceConfig *cfg);
```

with `t = clamp(fuel, fuel_min, fuel_max) / fuel_max`, `radius = t · radius_max`,
`intensity = t · intensity_max`. New `BalanceConfig` fields:
`campfire_light_radius_max = 18.0f`, `campfire_light_intensity_max = 1.0f`. `sim_tick()`
calls it right after `elephant_state_tick()` and stores the result in
`GoldfishContext.campfire_light`.

**Rationale**: FR-011 requires a linear map with zero fuel ⇒ zero intensity and no
literals in logic; the spec's Key Entities list "lighting radius/intensity endpoints" as
`BalanceConfig` entries. Storing the derived value in Goldfish satisfies FR-013
("platform MUST only read computed values") without giving the platform a core function
call per frame, and keeps the value out of save data by construction (Constitution I).

**Alternatives considered**:
- *Platform computes `radius = fuel/100 · max`*: violates FR-013 and duplicates the rule
  in a file host tests cannot compile. Rejected.
- *Store the light in `ElephantState`*: it is a per-tick derived view, not a persistent
  invariant; would risk being serialized in M5. Rejected (Constitution I).

## D4. HUD formatting in the core: truncating percent, `MM:SS` clamped at `99:59`

**Decision**: pure formatters in `src/core/hud_format.c` with no `stdio.h` (manual digit
emission), writing into fixed-size buffers:

| Field | Buffer | Rule |
|---|---|---|
| `fuel_text` | `char[12]` | `NN / 100` where `NN = (u32)clamp(fuel,0,100)` (truncation) |
| `timer_text` | `char[6]` | `MM:SS`; `total = (u32)clamp(session_time_sec, 0, 5999)`; `MM = total/60`, `SS = total%60` |
| `best_text` | `char[12]` | `Best: MM:SS`, or `Best: --:--` when `best_time_sec <= 0.0f` |

`hud_snapshot_build(const ElephantState *es, HudSnapshot *out)` fills all three; every
write is bounds-checked against the declared capacity.

**Rationale**: FR-013 puts "decay, timer, and lighting-mapping computations" in core, and
SC-008 requires host coverage of FR-012's formatting, which is only possible if the
strings are produced by core code. Truncation is the least surprising reading of "integer
percent" and avoids a `99.6 → 100` readout while the fire is still burning. Clamping at
`99:59` keeps the layout fixed-width (5 characters) and is the spec's explicitly allowed
choice ("clamps or rolls to `100:00`"). Manual digits avoid `snprintf`'s locale/float
behaviour and keep core's header allow-list intact.

**Alternatives considered**:
- *`snprintf("%02u:%02u")` in core*: adds `<stdio.h>` and a formatting dependency to a
  hardware-free module for four digits; also drags in newlib's printf on the Wii.
  Rejected.
- *Round-half-up percent*: reads better at `99.5`, but makes `0.4` show `0` and `0.6` show
  `1` — a discontinuous HUD for a continuous value. Truncation chosen and pinned by test.
- *Roll timer to `100:00`*: variable width, complicates HUD alignment. Rejected.

## D5. HUD text rendering: GRRLIB system font, with a primitive fallback

**Decision**: `main.c` calls `GRRLIB_InitSystemFont()` after `GRRLIB_Init()` and
`GRRLIB_ExitSystemFont()` before `GRRLIB_Exit()`. `platform_render_frame()` draws the
three `HudSnapshot` strings with
`GRRLIB_PrintfSystemFont(x, y, text, PLATFORM_HUD_FONT_SIZE, PLATFORM_HUD_COLOR)` after
`GRRLIB_2dMode()` restores 2D projection. If `GRRLIB_InitSystemFont()` returns non-zero,
the platform sets a static `g_hud_text_ok = false`, skips all text, and draws a
fuel-proportion bar instead (background rectangle + fill rectangle via `GRRLIB_DrawImg`-
free primitives), so the HUD degrades to a bar rather than garbage or a crash.

**Rationale**: the system-font API is declared in the installed GRRLIB
(`/opt/devkitpro/portlibs/wii/include/grrlib/GRRLIB__lib.h:189`) and needs no asset, no
TTF licence question, and no bin2s step — the smallest change that satisfies FR-012. The
spec's edge case explicitly asks for a defined fallback when font support is missing.

**Risk and decision rule** (must be resolved during implementation, task T004):
`GRRLIB_InitSystemFont()` is backed by libogc's `SYS_InitFont` (console system font). If
it fails under Dolphin/homebrew, the fallback is **not** acceptable as the final M2 state
(FR-012 mandates text). In that case, embed a redistributable TTF in `assets/` (already
declared as `DATA := assets` in the Makefile, so `bin2s` exposes it as a symbol) and use
`GRRLIB_LoadTTF` + `GRRLIB_PrintfTTF`. The spike outcome is recorded in the M2 completion
report; no spec change is required because the HUD contract is the formatted strings, not
the rasteriser.

**Alternatives considered**:
- *`GRRLIB_LoadTTF` from the SD card*: requires an asset on the SD root and `fatInit`,
  adding an M5-style I/O dependency to M2. Rejected unless the system font fails.
- *Bitmap font via `GRRLIB_LoadBMF`*: needs a generated `.bmf` asset and a generator
  script; more moving parts than the system font. Rejected.
- *No text, bar only*: fails FR-012 outright. Rejected.

## D6. Session semantics: single continuous session, no reset, no best-time write

**Decision**: the session starts once at boot (`elephant_state_init`). Reaching fuel 0
puts the fire in an "extinguished" state — light intensity 0, HUD reads `0 / 100` — but
the simulation keeps ticking and the timer keeps counting. There is no game-over, no
restart, and no `best_time_sec` write in M2; HOME exits the app as in M1.

**Rationale**: the spec's Assumptions state "Session start begins when the player gains
control in M2's minimal loop; menu/reset flow is defined in the plan" and "Best-time
recording UI is display-only in M2; persistence arrives in M5". A reset would need a
`goldfish_ctx_init` + `elephant_state_init` path and a UI to trigger it — both belong to
M5's menu work. Keeping the clock running past 0 also makes SC-005 observable (the tester
watches the exact tick the fire dies).

**Alternatives considered**: auto-restart on fuel 0 — hides the failure moment and makes
SC-005 timing-dependent on a reset path. Rejected.

## D7. Platform render signature and draw order

**Decision**: `platform_render_frame(const ElephantState *es, const GoldfishContext *gc)`,
called once per frame from `main.c`. Order inside the function:

1. 3D: camera → `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true)` → ambient + campfire
   diffuse light from `gc->campfire_light` → ground panel → player cube.
2. `GRRLIB_2dMode()`.
3. HUD: `hud_snapshot_build(es, &snap)` (stack local) → three
   `GRRLIB_PrintfSystemFont` calls, or the fallback bar.
4. Return; `main.c` keeps the single `GRRLIB_Render()`.

**Rationale**: `GRRLIB_2dMode()` is the documented way to reset the projection after 3D
(`GRRLIB__lib.h:157`), and drawing text last keeps it on top without depth-test tricks.
Passing `ElephantState` by const pointer is read-only and preserves the platform→core
dependency direction (Constitution IV). The 3D `GRRLIB_3dMode(..., false, true)` line is
retained exactly as fixed in M1 — `normalmode=true` is required because GRRLIB primitives
emit `GX_Normal3f32` (M1 render bug).

**Alternatives considered**: separate `platform_hud_draw()` call from `main.c` — two
functions that must agree on when 2D mode is active; a single render entry point is
harder to misuse. Rejected.

## D8. Test strategy: double-precision reference recurrence, tolerance `1e-4f`

**Decision**: `tests/test_fuel_decay.c` computes the expected fuel with a `double`
accumulation of the same recurrence (`f -= (base + t·difficulty)·dt; t += dt`) and compares
against the core's `f32` result with an absolute tolerance of `1e-4f`. Determinism is
tested by running two `ElephantState` instances for 3,600 ticks and `memcmp`-ing them
(SC-006), not by comparing to a hard-coded float literal. The "first zero" tick is found
by stepping until `campfire_fuel == 0.0f` and asserted to be within ±1 tick of the
closed-form root of `n·dt·base + difficulty·dt²·n(n−1)/2 = fuel_start` (SC-005).

**Rationale**: a tolerance-based comparison against an independently written reference
catches formula errors without pinning IEEE bit patterns that differ between host clang
and devkitPPC gcc; `memcmp` catches nondeterminism (uninitialised padding, hidden state)
that a tolerance comparison would miss. `-ffp-contract=off` in `HOST_CFLAGS` already
prevents FMA contraction from changing results between builds.

**Alternatives considered**: exact `ASSERT_EQ_F` on hard-coded values — brittle across
compilers and optimisation levels, and it would not distinguish a formula bug from a
rounding difference. Rejected.
