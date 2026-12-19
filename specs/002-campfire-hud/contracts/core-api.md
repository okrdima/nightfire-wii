# Contract: Core C API — M2 delta (`src/core/`)

**Feature**: `002-campfire-hud` | **Date**: 2026-12-19
**Scope**: Public surface added or changed in M2. Everything not listed here is unchanged
from [`specs/001-engine-skeleton/contracts/core-api.md`](../../001-engine-skeleton/contracts/core-api.md).
Types are defined in [data-model.md](../data-model.md).

**Hard rules for every header in `src/core/`** (unchanged, re-asserted):
- No `#include` of `gccore.h`, `ogc*`, `wiiuse/*`, `grrlib.h`, or any devkitpro header.
- Standard C11 only: `<stdint.h>`, `<stdbool.h>`, `<string.h>`, `<math.h>` at most. **No
  `<stdio.h>`** — M2 formats digits manually (research D4).
- No heap, no mutable globals, no wall-clock access, no libc `rand`.
- Every function is deterministic: same inputs ⇒ same outputs.

---

## `balance_config.h` (extended)

```c
typedef struct BalanceConfig {
    /* ... M1 fields unchanged ... */
    f32 fuel_start, fuel_min, fuel_max;   /* 100, 0, 100                 */
    f32 base_drain_per_sec;               /* 1.0f                        */
    f32 difficulty_factor;                /* 0.05f                       */
    f32 campfire_light_radius_max;        /* 18.0f   (M2, new)           */
    f32 campfire_light_intensity_max;     /* 1.0f    (M2, new)           */
    u32 carry_limit;                      /* 3      (M3)                 */
    f32 stoke_min, stoke_max;             /* 15, 30 (M3)                 */
} BalanceConfig;

BalanceConfig balance_config_default(void);
```

`balance_config_default()` returns the frozen table above. Callers must not rely on field
order across milestones; access by name.

---

## `elephant_state.h` (behaviour change, same signature)

```c
void elephant_state_init(ElephantState *es, u32 world_seed);
void elephant_state_tick(ElephantState *es);
```

`elephant_state_tick()` now performs, in this exact order (FR-008/009/010):

1. `drain = balance.base_drain_per_sec + session_time_sec * balance.difficulty_factor`
2. `campfire_fuel -= drain * SIM_DT_SEC`
3. clamp `campfire_fuel` to `[balance.fuel_min, balance.fuel_max]`
4. `session_time_sec += SIM_DT_SEC`

Guarantees after every call: `fuel_min <= campfire_fuel <= fuel_max`;
`session_time_sec >= 0`; `best_time_sec` unchanged; no other field touched.
`elephant_state_init()` sets `campfire_fuel = fuel_start`, `session_time_sec = 0`, leaves
`best_time_sec` untouched (caller-owned in M2), and installs
`balance_config_default()`.

---

## `campfire_light.h` (new)

```c
typedef struct CampfireLight {
    f32 radius;      /* world units, 0 .. radius_max   */
    f32 intensity;   /* 0 .. intensity_max             */
} CampfireLight;

/* Pure: t = clamp(fuel, fuel_min, fuel_max) / fuel_max;
 * radius = t * cfg->campfire_light_radius_max;
 * intensity = t * cfg->campfire_light_intensity_max.
 * fuel <= fuel_min  => {0.0f, 0.0f}. Never reads state, never allocates. */
CampfireLight campfire_light_from_fuel(f32 fuel, const BalanceConfig *cfg);
```

Conformance: `fuel=100 ⇒ (18.0, 1.0)`; `fuel=50 ⇒ (9.0, 0.5)`; `fuel=0 ⇒ (0.0, 0.0)`
with the default config (FR-011 scenarios 1–3).

---

## `hud_format.h` (new)

```c
#define HUD_TEXT_FUEL 12   /* "100 / 100" + NUL            */
#define HUD_TEXT_TIME 6    /* "99:59" + NUL                */
#define HUD_TEXT_BEST 12   /* "Best: 99:59" + NUL          */

typedef struct HudSnapshot {
    char fuel_text[HUD_TEXT_FUEL];
    char timer_text[HUD_TEXT_TIME];
    char best_text[HUD_TEXT_BEST];
} HudSnapshot;

/* "MM:SS" for a non-negative seconds value; clamps to "99:59"; floors to
 * whole seconds. Writes at most `cap` bytes including the NUL. */
void hud_format_time(f32 seconds, char *out, u32 cap);

/* "NN / 100" with NN = truncated integer percent of fuel, clamped 0..100. */
void hud_format_fuel(f32 fuel, char *out, u32 cap);

/* Fills all three fields; never writes outside the struct. */
void hud_snapshot_build(const ElephantState *es, HudSnapshot *out);
```

Pinned outputs (host-tested, see [data-model.md](../data-model.md) §6):
`fuel 87.504 → "87 / 100"`, `time 3599 → "59:59"`, `time ≥ 6000 → "99:59"`,
`best 0 → "Best: --:--"`, `best 92.4 → "Best: 01:32"`.

---

## `goldfish_ctx.h` (extended)

```c
typedef struct GoldfishContext {
    /* ... M1 fields unchanged ... */
    PlayerTransform player;
    CampfireLight   campfire_light;   /* M2: derived each tick, never persisted */
} GoldfishContext;
```

`goldfish_ctx_init()` zeroes `campfire_light` along with the rest of the struct.
No serializer may include this field (M5 conformance test).

---

## `sim.h` / `sim.c` (internal order change only)

Signature unchanged. Fixed step order becomes:

```
1.  elephant_state_tick()
1b. goldfish->campfire_light = campfire_light_from_fuel(elephant->campfire_fuel,
                                                        &elephant->balance)
2.  input_history push
3.  player movement + aim
4.  visible set
5.  telemetry
```

---

## Conformance checklist (host tests must prove)

- [ ] 600 ticks from `fuel_start = 100` with the default config ⇒ fuel
      `87.50417 ± 1e-4` (US1 scenario 1).
- [ ] Fuel clamps to exactly `0.0f` and never goes negative; clamps at `fuel_max` if
      seeded above it (FR-009).
- [ ] `session_time_sec` advances by exactly `SIM_DT_SEC` per tick for 3,600 ticks
      (FR-010).
- [ ] Two states ticked 3,600 times with identical seeds are `memcmp`-identical (SC-006).
- [ ] First-zero tick matches the closed-form recurrence within ±1 tick (SC-005).
- [ ] `campfire_light_from_fuel` endpoints and midpoint: `(18,1)`, `(9,0.5)`, `(0,0)`
      (FR-011).
- [ ] `hud_format_*` produce the exact pinned strings, including the placeholder and the
      `99:59` clamp (FR-012).
- [ ] `hud_snapshot_build` leaves no field unterminated for any fuel/time/record value.
- [ ] `src/core/` still contains no hardware headers, no heap calls, no `stdio.h`.
