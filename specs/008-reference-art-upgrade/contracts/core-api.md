# Core API Contract: M8 — Reference Art Upgrade

**Feature**: `specs/008-reference-art-upgrade`
**Scope**: Core visual helpers in `src/core/` extended for M8
(`visual_theme`, `visual_motion`, `decor_layout`). All modules remain
hardware-free standard C11, no heap, no mutable globals, no wall-clock access,
no `CoreRng` use, and no writes to `ElephantState` or `GoldfishContext`.

This contract layers on top of
`specs/007-visual-identity-pass/contracts/core-api.md`. M7 methods keep their
contracts unless extended below. `ElephantState`, `GoldfishContext`,
`BalanceConfig`, gameplay modules, and save code are **not changed**.

---

## 1. `visual_theme.h` — Palette Extension

```c
typedef enum VisualRole {
    /* 0..16 unchanged from M7 */
    VISUAL_ROLE_NIGHT_VOID = 0,
    /* ... existing roles ... */
    VISUAL_ROLE_UI_TRACK,            /* 16 */

    /* M8 additions */
    VISUAL_ROLE_HERO_PARKA,          /* 17: 0xD96B2BFF */
    VISUAL_ROLE_HERO_COLLAR,         /* 18: 0xE8B56AFF */
    VISUAL_ROLE_HERO_TROUSER,        /* 19: 0x4B4B33FF */
    VISUAL_ROLE_HERO_BOOT,           /* 20: 0x2B1D14FF */
    VISUAL_ROLE_HERO_PACK,           /* 21: 0x6E4B2AFF */
    VISUAL_ROLE_HERO_BEDROLL,        /* 22: 0xC9B48CFF */
    VISUAL_ROLE_HERO_SKIN,           /* 23: 0xC98F6BFF */
    VISUAL_ROLE_HERO_CAP,            /* 24: 0x7E3A1CFF */
    VISUAL_ROLE_ENEMY_STONE,         /* 25: 0x2A2E3AFF */
    VISUAL_ROLE_ENEMY_STONE_DARK,    /* 26: 0x161A24FF */
    VISUAL_ROLE_PINE_LIGHT,          /* 27: 0x244230FF */
    VISUAL_ROLE_PINE_DARK,           /* 28: 0x132A20FF */
    VISUAL_ROLE_BARK,                /* 29: 0x33241AFF */
    VISUAL_ROLE_ASH,                 /* 30: 0x1E1B1DFF */
    VISUAL_ROLE_SMOKE,               /* 31: 0x6B707AFF */
    VISUAL_ROLE_COUNT                /* 32 */
} VisualRole;
```

### Rules

- Existing roles 0..16 and their exact RGBA values MUST NOT change.
- `VISUAL_ROLE_COUNT == 32`; `sizeof(VisualPalette) == 128`.
- `visual_color()`, `visual_mix_rgba()`, `visual_scale_rgba()` semantics are
  unchanged; invalid roles still return `VISUAL_ROLE_NIGHT_VOID`.
- The palette remains `static const` in `.rodata`; `visual_palette()` returns
  the immutable table pointer.

### Host tests (`tests/test_m7_visual_identity.c` updated +
`tests/test_m8_reference_art.c`)

- Exact values for all 32 roles; first 17 identical to M7; new 15 exact bytes.
- `VISUAL_ROLE_COUNT == 32`, `sizeof(VisualPalette) == 128`.
- Invalid role still returns `NIGHT_VOID`; mix/scale behavior unchanged.

---

## 2. `visual_motion.h` — Carried Bundle Helper

```c
/* Number of visible carried-wood stick segments (0..4). Pure. */
u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit);
```

### Rules

- If `carried_count == 0` or `carry_limit == 0`: return `0`.
- Clamp `carried = min(carried_count, carry_limit)`.
- If `carry_limit == 1`: return `1` (since `carried >= 1`).
- Otherwise return `1u + ((carried - 1u) * 3u) / (carry_limit - 1u)`.
- Result is always in `[0, 4]`, monotonic non-decreasing in `carried_count`,
  equals `4` when `carried_count >= carry_limit` and `carry_limit > 0`.
- Integer arithmetic only; no overflow for expected limits (`<= MAX_CARRIED`,
  and safe with 32-bit math for larger inputs via clamping before multiply:
  multiply `(carried - 1) <= carry_limit - 1`; if limits can be large, use
  64-bit or restructure; tests cover normal carry limits `0..64`).

All existing `visual_motion` functions keep their M7 contracts.

### Host tests

- `(0,8)->0`, `(1,8)->1`, `(4,8)->2`, `(8,8)->4`, `(99,8)->4`.
- `(0,0)->0`, `(5,0)->0`, `(1,1)->1`.
- Monotonic across `0..limit` for limits `1..16`; result always `<= 4`.
- Determinism across repeated calls.

---

## 3. `decor_layout.h` — Dense Forest Layout

```c
#define MAX_DECOR 160
#define DECOR_TARGET_COUNT 144
#define DECOR_PINE_RING_COUNT 48
#define DECOR_PINE_RING_MIN_FRAC 0.68f
#define DECOR_PINE_RING_MAX_FRAC 0.94f
#define DECOR_INNER_CLEAR_RADIUS 6.0f
#define DECOR_PROP_CLEARANCE 2.5f
#define DECOR_MIN_SPACING 1.6f
#define DECOR_EDGE_MARGIN 1.0f
#define DECOR_MAX_ATTEMPTS 24

typedef enum DecorKind {
    DECOR_PINE = 0,
    DECOR_BUSH,
    DECOR_ROCK,
    DECOR_GRASS,
    DECOR_MUSHROOM,
    DECOR_LANTERN,
    DECOR_FALLEN_LOG,
    DECOR_KIND_COUNT /* 7 */
} DecorKind;

typedef struct DecorInstance {
    f32 x, z;
    f32 yaw_deg;
    f32 scale;
    u8  kind;
    u8  variant;
    u8  active;
    u8  pad;
} DecorInstance;

u32 decor_layout_generate(DecorInstance *out, u32 cap,
                          u32 world_seed, f32 world_half_size,
                          const StaticProp *props, u32 prop_count);
```

### `decor_layout_generate` behavior

**Preconditions / edge handling** (unchanged): `out == NULL` or `cap == 0`
returns 0; `props == NULL` treats `prop_count` as 0; `prop_count > MAX_PROPS`
clamps; zero-fills `out[0..cap)` before placement; never writes outside
`out[0..cap)`.

**Placement**:

1. `target = min(cap, DECOR_TARGET_COUNT)`.
2. **Pine ring phase** (`i = 0 .. min(DECOR_PINE_RING_COUNT, target) - 1`):
   - Deterministic angular sector: base angle `i / DECOR_PINE_RING_COUNT` of a
     full turn plus hash-jitter confined within the sector so ring pines do
     not cross into neighbours' sectors.
   - Radius in `[0.68, 0.94] * world_half_size`, scaled/clamped to
     `world_half_size - DECOR_EDGE_MARGIN` and ≥ `DECOR_INNER_CLEAR_RADIUS`.
   - `kind = DECOR_PINE`; yaw/scale/variant from hash; `scale` in
     `kind_scale(DECOR_PINE)` range `0.90..1.40` (or a widened equivalent
     documented in implementation, still within decor scale bounds).
   - Retry up to `DECOR_MAX_ATTEMPTS` to satisfy bounds, fire keep-out, active
     prop clearance, and spacing against already-placed entries.
   - If `props == NULL` and `world_half_size == 30.0f`, all 48 ring slots are
     expected to succeed (full ring around clearing).
3. **Mixed scatter phase** (remaining slots up to `target`):
   - Deterministic band/radius/angle draw as in M7, with existing rejection
     rules (bounds, fire keep-out, prop clearance, spacing).
   - Kind selection by band:
     - **outer** (`radius >= 0.62 * half` until limit): pines + bushes +
       rocks + fallen logs + grass + mushrooms + lanterns,
     - **mid** (`0.38..0.62 * half`): bushes + rocks + fallen logs + grass +
       mushrooms + lanterns (no pines),
     - **inner** (`0.20..0.38 * half`, clamped to keep-out): grass + mushrooms +
       rocks only (no pines, no fallen logs, no lanterns).
   - Lantern cap remains 4 across the whole layout (excess becomes bush).
   - `DECOR_FALLEN_LOG` may only appear outside the inner band.
4. Return active count placed.

### Invariants

- Byte-identical output for identical inputs; different seed changes output.
- All bounds, fire keep-out (`r ≥ 6.0`), prop clearance (`≥ 2.5`), and spacing
  (`≥ 1.6`) invariants hold for every active instance.
- `kind < DECOR_KIND_COUNT`, `variant <= 3`, `active ∈ {0,1}`, `yaw ∈ [0,360]`,
  scale within `[0.5, 1.4]` (kind-dependent ranges).
- No EGM writes, no `CoreRng`, no heap, no wall clock.
- `sizeof(DecorInstance) == 20`.

### Host tests

- Updated pins in `test_m7_visual_identity.c`:
  `MAX_DECOR == 160`, `DECOR_TARGET_COUNT == 144`,
  `DECOR_KIND_COUNT == 7`, `sizeof(DecorInstance) == 20`, unchanged spacing/
  clearance/keep-out/margin/attempt constants.
- `test_m8_reference_art.c`:
  - Pine-ring test: `decor_layout_generate` with `props=NULL, half=30` yields
    at least `DECOR_PINE_RING_COUNT` active pines in the outer ring (expect
    exactly 48 for the project seed), distributed over all four quadrants.
  - Determinism: same seed → `memcmp == 0`; different seed differs.
  - Invariants across seeds and active props: bounds, keep-out, prop
    clearance, spacing, kind/variant/active ranges, total `<= 144`, lantern
    cap `<= 4`.
  - Inner-band rule: active instances with `r < 0.38 * half` have kind in
    `{GRASS, MUSHROOM, ROCK}` only; no pine/log/lantern/tall clutter.
  - Fallen logs: across a set of test seeds, at least one active
    `DECOR_FALLEN_LOG` appears outside `DECOR_INNER_CLEAR_RADIUS` (or at
    least deterministic fallback selection when band allows).
  - Capacity edges (`cap` 0, 1, 8, 48, `MAX_DECOR`): no out-of-range writes;
    `n <= cap`; unused left zero/`active=0`.
  - Menu props NULL path produces a complete backdrop.

---

## 4. Inclusion and Build Rules

- Core modules include only standard C headers and existing core headers.
- No `gccore.h`, `ogc/*`, `wiiuse/*`, `grrlib.h`, `fat.h`.
- No `malloc/calloc/realloc/free(`; no `rand/srand/time/clock/gettimeofday/`
  `mach_absolute_time(`.
- `make test` compiles all `src/core/*.c` + `tests/*.c` with native clang
  `-std=c11 -Wall -Wextra -Werror -ffp-contract=off` and no devkitPro paths.
- Existing M1–M7 core tests must remain green; EGM layout pins unchanged.

---

## 5. Test Registration

- Update `tests/test_m7_visual_identity.c` pins in place (deliberate M8
  palette/decor extension).
- Add `tests/test_m8_reference_art.c` defining:
  ```c
  void nf_suite_m8_reference_art_run(void);
  ```
- Register the call in `tests/test_main.c` after the M7 suite.
- Tests use only `tests/test_harness.h` and core public headers; no platform
  headers.
