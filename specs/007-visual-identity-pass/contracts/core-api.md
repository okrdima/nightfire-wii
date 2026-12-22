# Core API Contract: M7 — Visual Identity Pass

**Feature**: `specs/007-visual-identity-pass`
**Scope**: Four new pure-core modules in `src/core/`. All are hardware-free
standard C11, no heap, no globals with mutable state, no wall-clock access, no
`CoreRng` use, and no writes to `ElephantState` or `GoldfishContext`.

These modules are the host-testable half of M7. Platform code consumes them; it
does not duplicate their rules.

---

## 1. `visual_theme.h`

```c
#ifndef NF_CORE_VISUAL_THEME_H
#define NF_CORE_VISUAL_THEME_H

#include "core_types.h"

typedef enum VisualRole {
    VISUAL_ROLE_NIGHT_VOID = 0,
    VISUAL_ROLE_GROUND_SHADOW,
    VISUAL_ROLE_AMBIENT_NIGHT,
    VISUAL_ROLE_FIRELIT_GROUND,
    VISUAL_ROLE_FIRE_ORANGE,
    VISUAL_ROLE_FIRE_AMBER,
    VISUAL_ROLE_FIRE_CORE,
    VISUAL_ROLE_WOOD,
    VISUAL_ROLE_WOOD_DARK,
    VISUAL_ROLE_STONE,
    VISUAL_ROLE_PLAYER,
    VISUAL_ROLE_ENEMY_BODY,
    VISUAL_ROLE_ENEMY_EYES,
    VISUAL_ROLE_UI_CREAM,
    VISUAL_ROLE_UI_ACCENT,
    VISUAL_ROLE_UI_PANEL,
    VISUAL_ROLE_UI_TRACK,
    VISUAL_ROLE_COUNT
} VisualRole;

typedef struct VisualPalette {
    u32 rgba[VISUAL_ROLE_COUNT];
} VisualPalette;

const VisualPalette *visual_palette(void);
u32 visual_color(VisualRole role);
u32 visual_mix_rgba(u32 a, u32 b, u32 t_q8);
u32 visual_scale_rgba(u32 rgba, u32 scale_q8);

#endif
```

### `visual_palette`

- **Returns** a pointer to the immutable `.rodata` palette. Never NULL.
- The returned table is identical on every call and every platform.
- Callers must not write through the pointer (the type is `const`).

### `visual_color`

- Returns `palette.rgba[role]` for `0 <= role < VISUAL_ROLE_COUNT`.
- Returns `palette.rgba[VISUAL_ROLE_NIGHT_VOID]` for an out-of-range role.
- Pure; no state.

### `visual_mix_rgba`

- Interprets `a` and `b` as `0xRRGGBBAA`.
- `t_q8 == 0` → `a`; `t_q8 == 255` → `b`; `t_q8 > 255` is clamped to 255.
- Each channel: `a_ch + (b_ch - a_ch) * t_q8 / 255`, rounded toward zero,
  clamped to `[0,255]`.
- Integer-only; byte-identical on host and Wii.

### `visual_scale_rgba`

- Multiplies each of R/G/B/A by `scale_q8 / 255`; `scale_q8 == 255` returns the
  input unchanged; `scale_q8 > 255` is clamped.
- Integer-only; used for fades and dim overlays.

### Host tests

- Exact palette values for all 17 roles.
- `VISUAL_ROLE_COUNT == 17`, `sizeof(VisualPalette) == 68`.
- `visual_color(VISUAL_ROLE_COUNT)` and `visual_color(-1)` return night void.
- Mix endpoints, midpoint, clamp, no channel overflow.
- Scale endpoints, clamp, no channel overflow.

---

## 2. `visual_motion.h`

```c
#ifndef NF_CORE_VISUAL_MOTION_H
#define NF_CORE_VISUAL_MOTION_H

#include "core_types.h"

typedef struct VisualCompass {
    f32 dir_x;
    f32 dir_z;
    f32 intensity;
    u8  visible;
    u8  pad[3];
} VisualCompass;

u32 visual_hash32(u32 x);
u32 visual_hash2(u32 a, u32 b);
f32 visual_unit_f32(u32 h);
f32 visual_flicker01(u32 tick, u32 salt);
s32 visual_sin_q15(u32 phase);
s32 visual_cos_q15(u32 phase);
void visual_orbit_xz(u32 tick, f32 radius, u32 phase_step,
                     f32 *out_x, f32 *out_z);
f32 visual_approach(f32 current, f32 target, u32 factor_q8);
VisualCompass visual_compass(f32 player_x, f32 player_z,
                             f32 fire_x, f32 fire_z,
                             f32 near_radius, f32 far_radius);
f32 visual_fade_in(u32 tick, u32 duration_ticks);

#endif
```

### `visual_hash32` / `visual_hash2`

- Pure integer mix (Murmur3-style finalizer for `hash32`; `hash2(a,b)` mixes
  `a` with `hash32(b + 0x9E3779B9u)`).
- Same inputs → same output on every platform.
- Different inputs are not guaranteed distinct, but the avalanche is good enough
  for decoration and flicker.

### `visual_unit_f32`

- `(f32)(h >> 8) * (1.0f / 16777216.0f)`.
- Always in `[0.0f, 1.0f)`; exact in `f32` (24-bit numerator).

### `visual_flicker01`

- Keyframe interval: 8 ticks.
- `k = tick >> 3`, `f = tick & 7`.
- `a = visual_unit_f32(visual_hash2(k, salt))`,
  `b = visual_unit_f32(visual_hash2(k + 1, salt))`.
- Returns `a + (b - a) * (f / 8.0f)`.
- Range `[0,1]`; deterministic; no wall clock.

### `visual_sin_q15` / `visual_cos_q15`

- 256-entry `s16` table, `round(sin(2π i / 256) * 32767)`.
- `phase` is a full `u32` turn; index = `(phase >> 24) & 0xFF`.
- `visual_sin_q15(0) == 0`, `visual_sin_q15(0x40000000u) == 32767`,
  `visual_sin_q15(0x80000000u) == 0`,
  `visual_sin_q15(0xC0000000u) == -32767`.
- `visual_cos_q15(phase) == visual_sin_q15(phase + 0x40000000u)`.
- Range `[-32767, 32767]`; integer-only.

### `visual_orbit_xz`

- Computes `phase = (u32)((u64)tick * (u64)phase_step)`.
- `*out_x = radius * visual_cos_q15(phase) / 32768.0f`;
  `*out_z = radius * visual_sin_q15(phase) / 32768.0f`.
- Radius is preserved within table quantization (`|sqrt(x²+z²) - radius|` small).
- NULL `out_x`/`out_z` are ignored (the function writes only non-NULL outputs).

### `visual_approach`

- `factor_q8` clamped to `[0,256]`.
- Returns `current + (target - current) * (factor_q8 / 256.0f)`.
- `factor_q8 == 0` → `current`; `256` → `target`.
- No overshoot for `factor_q8 <= 256`.

### `visual_compass`

- `dx = fire_x - player_x`, `dz = fire_z - player_z`, `d2 = dx*dx + dz*dz`.
- If `near_radius <= 0` or `far_radius <= near_radius`, treat the ramp as
  `near = 0`, `far = max(far_radius, 1)`.
- If `d2 < near*near`: `visible = 0`, `intensity = 0`, `dir_x = dir_z = 0`.
- Else: `d = sqrtf(d2)`, `dir = (dx/d, dz/d)`,
  `intensity = clamp((d - near) / (far - near), 0, 1)`, `visible = 1`.
- Zero distance never divides by zero.
- `pad[3]` is zero-filled.
- No gameplay effect; the platform only draws from it.

### `visual_fade_in`

- `duration_ticks == 0` → `1.0f`.
- Else `clamp((f32)tick / (f32)duration_ticks, 0.0f, 1.0f)`.

### Host tests

- Hash determinism and avalanche sanity.
- `visual_unit_f32` range and exact endpoints.
- Flicker range over 10,000 ticks, bounded tick-to-tick delta, determinism.
- Sine anchors, range, quadrant monotonicity, `sin(x+π) == -sin(x)`.
- Orbit radius preservation and determinism.
- Approach endpoints, monotonicity, clamp, no overshoot.
- Compass hidden near, partial mid, full far, normalized direction, zero
  distance safe, invalid ranges safe.
- Fade endpoints and clamp.
- `sizeof(VisualCompass) == 16`.

---

## 3. `decor_layout.h`

```c
#ifndef NF_CORE_DECOR_LAYOUT_H
#define NF_CORE_DECOR_LAYOUT_H

#include "core_types.h"
#include "elephant_state.h"   /* StaticProp, MAX_PROPS */

#define MAX_DECOR 96
#define DECOR_TARGET_COUNT 72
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
    DECOR_KIND_COUNT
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

#endif
```

### `decor_layout_generate`

**Preconditions**:
- `out != NULL` or `cap == 0`.
- `props != NULL` or `prop_count == 0`.
- `world_half_size > 0`.

**Behavior**:
1. If `out == NULL` or `cap == 0`, return 0.
2. Zero-fill `out[0..cap)` (all fields, including `active`).
3. `target = min(cap, DECOR_TARGET_COUNT)`.
4. For `i` in `[0, target)`:
   - Draw a band from `visual_hash2(world_seed, 0x1000u + i)`:
     outer 60%, mid 30%, inner 10%.
   - Draw radius within the band, clamped to
     `[DECOR_INNER_CLEAR_RADIUS, world_half_size - DECOR_EDGE_MARGIN]`.
   - Draw angle phase and convert with `visual_cos_q15`/`visual_sin_q15`.
   - Choose `kind` from the band (inner: grass/mushroom/rock; mid/outer:
     pine/bush/rock/grass/mushroom/lantern; lantern count capped at 4).
   - Reject if outside bounds, inside the fire clear radius, within
     `DECOR_PROP_CLEARANCE` of an active prop, or within `DECOR_MIN_SPACING`
     of an already-placed decor. Retry up to `DECOR_MAX_ATTEMPTS`; on failure,
     skip this instance (leave it inactive).
   - On success, fill position, yaw (`0..360`), scale (kind-dependent
     `0.5..1.4`), `kind`, `variant` (`0..3`), `active = 1`.
5. Return the number of active instances placed.

**Postconditions**:
- No write outside `out[0..cap)`.
- Every active instance satisfies the bounds, fire keep-out, prop clearance, and
  spacing rules.
- Same inputs → byte-identical output.
- No EGM writes, no `CoreRng`, no heap, no wall clock.

### Host tests

- Same seed twice → `memcmp == 0`.
- Different seeds → at least one byte differs.
- All active instances in bounds, outside fire clear, clear of props, spaced.
- `cap == 0`, `cap == 1`, `cap == 8`, `cap == MAX_DECOR` never write out of
  range.
- `props == NULL, prop_count == 0` works (menu backdrop).
- Kind values are `< DECOR_KIND_COUNT`; `active` is 0 or 1; `variant <= 3`.
- `sizeof(DecorInstance) == 20`, `MAX_DECOR == 96`.

---

## 4. `pixel_font.h`

```c
#ifndef NF_CORE_PIXEL_FONT_H
#define NF_CORE_PIXEL_FONT_H

#include "core_types.h"

#define PIXEL_FONT_GLYPH_W 5
#define PIXEL_FONT_GLYPH_H 7
#define PIXEL_FONT_FIRST 0x20
#define PIXEL_FONT_LAST 0x7E
#define PIXEL_FONT_GLYPH_COUNT 95
#define PIXEL_FONT_CELL_W 8
#define PIXEL_FONT_CELL_H 8
#define PIXEL_FONT_ATLAS_COLS 16
#define PIXEL_FONT_ATLAS_ROWS 6

const u8 *pixel_font_glyph(char c);
u32 pixel_font_glyph_index(char c);
u32 pixel_font_advance(u32 scale, u32 tracking);
u32 pixel_font_text_width(const char *text, u32 scale, u32 tracking);
u32 pixel_font_text_height(u32 scale);

#endif
```

### `pixel_font_glyph`

- Returns a pointer to 7 bytes. Row `r` is `glyph[r]`; bits `0..4` are the five
  columns, bit 4 = leftmost.
- For `0x20 <= c <= 0x7E`, returns that character's glyph.
- For any other `c`, returns the `?` glyph.
- Never NULL.

### `pixel_font_glyph_index`

- Returns `c - 0x20` for printable ASCII, otherwise the `?` index (`0x3F - 0x20
  = 31`).
- Range `0..94`.

### `pixel_font_advance`

- `(PIXEL_FONT_GLYPH_W + tracking) * scale`.
- `tracking` and `scale` are clamped to avoid zero/overflow: `scale == 0` → 0;
  `tracking > 8` → 8.

### `pixel_font_text_width`

- Sums `pixel_font_advance()` for each character, then subtracts one trailing
  `tracking * scale` (so the last glyph has no trailing gap).
- Empty string → 0.
- NULL → 0.

### `pixel_font_text_height`

- `PIXEL_FONT_GLYPH_H * scale`.

### Host tests

- All 95 printable ASCII glyphs exist and are non-empty (at least one set bit).
- Unknown/control chars map to the `?` glyph.
- `glyph_index` range and mapping.
- Width of `"" == 0`, `"A" == 5*scale`, `"AB" == 10*scale + tracking*scale`.
- Height math.
- `PIXEL_FONT_GLYPH_COUNT == 95`, `ATLAS_COLS/ROWS == 16/6`.

---

## 5. Include and Build Rules

- The four modules include only `<stdbool.h>`, `<stdint.h>`, `<stddef.h>`,
  `<math.h>`, and existing core headers (`core_types.h`, `elephant_state.h`,
  `balance_config.h`).
- No `gccore.h`, `ogc/*`, `wiiuse/*`, `grrlib.h`, `fat.h`.
- No `malloc/calloc/realloc/free(`.
- No `rand/srand/time/clock/gettimeofday/mach_absolute_time(`.
- All state is passed by argument; the only mutable statics are inside
  `visual_motion.c`'s `const` sine table (read-only).
- `make test` compiles these modules with native clang and `-Werror`.

---

## 6. Test Registration

`tests/test_m7_visual_identity.c` defines:

```c
void nf_suite_m7_visual_identity_run(void);
```

`tests/test_main.c` adds the declaration and calls it after the M6 suite:

```c
nf_suite_m7_visual_identity_run();
```

The suite uses only `tests/test_harness.h` macros and the public headers above.
It does not include platform headers.
