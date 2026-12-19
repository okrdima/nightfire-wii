# Contract: Platform Interface — M2 delta (`src/platform/`)

**Feature**: `002-campfire-hud` | **Date**: 2026-12-19
**Scope**: Changes to the Wii-side layer. Unlisted behaviour is unchanged from
[`specs/001-engine-skeleton/contracts/platform-interface.md`](../../001-engine-skeleton/contracts/platform-interface.md).
API names verified against the installed headers:
`/opt/devkitpro/portlibs/wii/include/grrlib/GRRLIB__lib.h` (`GRRLIB_2dMode:157`,
`GRRLIB_PrintfSystemFont:189`) and `grrlib/GRRLIB_private.h`
(`GRRLIB_InitSystemFont:51`, `GRRLIB_ExitSystemFont:52`).

**Direction**: platform → core only. The platform reads `ElephantState`/`GoldfishContext`
and calls pure core formatters; it never assigns to either struct.

---

## `main.c` — boot and frame-loop changes

Boot sequence (delta from M1, exact order):

1. `VIDEO_Init()`, `GRRLIB_Init()`, `GRRLIB_SetBackgroundColour(...)` — unchanged.
2. **`GRRLIB_InitSystemFont()`** — record its return code in a static
   `bool g_hud_text_ok` (`0` ⇒ text path enabled).
3. `WPAD_Init()`, `WPAD_SetDataFormat(...)` — unchanged.
4. `GRRLIB_Camera3dSettings(...)` + `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true)` —
   `normalmode = true` is mandatory (M1 GX FIFO fix).
5. `elephant_state_init(&g_elephant, M1_WORLD_SEED)`, `goldfish_ctx_init(&g_goldfish)`.
6. Frame loop — unchanged except the render call becomes
   `platform_render_frame(&g_elephant, &g_goldfish)`.
7. Cleanup: `GRRLIB_ExitSystemFont()` **before** `GRRLIB_Exit()`.

Rules unchanged: no simulation math here, no allocation in the loop, single
`GRRLIB_Render()` per frame, HOME exits.

---

## `platform_render.h` — signature change

```c
/* Draw the 3D scene and the HUD overlay from read-only core state.
 * Never presents: main.c owns the single GRRLIB_Render() per frame. */
void platform_render_frame(const ElephantState *es, const GoldfishContext *gc);
```

New named constants (no magic numbers in draw code):

| Constant | Value | Meaning |
|---|---|---|
| `PLATFORM_HUD_X` | `24` | Left margin (pixels) |
| `PLATFORM_HUD_Y` | `24` | First line baseline (pixels) |
| `PLATFORM_HUD_LINE_H` | `30` | Line spacing (pixels) |
| `PLATFORM_HUD_FONT_SIZE` | `20` | System-font point size |
| `PLATFORM_HUD_COLOR` | `0xF2E6C8FFu` | Warm parchment text |
| `PLATFORM_HUD_BAR_W` / `_H` | `240` / `12` | Fallback fuel bar size |

---

## `platform_render.c` — frame contract

Order is fixed:

1. **3D scene** (as M1): chase camera → `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true)`
   → `GRRLIB_SetLightAmbient(...)` → campfire diffuse light → ground panel → player cube.
2. **Campfire light from core** (FR-011): the diffuse light is parameterised from
   `gc->campfire_light`, not from a literal:

   ```c
   GRRLIB_SetLightDiff(0u, (guVector){0.0f, 1.0f, 0.0f},
                       gc->campfire_light.radius,
                       gc->campfire_light.intensity,
                       DIFFUSE_LIGHT);
   ```

   When `intensity == 0.0f` the fire contributes nothing and only the ambient minimum
   lights the scene (FR-011 scenario 3).
3. **`GRRLIB_2dMode()`** — restore 2D projection for the overlay.
4. **HUD** (FR-012): build the snapshot with the pure core formatter, then draw:

   ```c
   HudSnapshot snap;
   hud_snapshot_build(es, &snap);                       /* core formatting */
   GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, PLATFORM_HUD_Y,
                           snap.fuel_text, PLATFORM_HUD_FONT_SIZE, PLATFORM_HUD_COLOR);
   /* timer_text on line 2, best_text on line 3 */
   ```

   Fallback when `GRRLIB_InitSystemFont()` failed: skip text entirely and draw a
   fuel-proportion bar (background + fill rectangles) at the HUD origin, so the overlay
   degrades to a bar and never renders garbage. The failure is logged once with
   `GRRLIB_GeckoPrintf`.
5. Return without presenting.

Prohibited in this file: fuel arithmetic, time arithmetic, `MM:SS` construction, any write
to `ElephantState`/`GoldfishContext`. If a number must appear on screen, it comes from
`HudSnapshot`.

---

## Verification hooks (quickstart V4–V6)

- HUD strings visibly tick: fuel decreases, timer increases, record line shows
  `Best: --:--` on a fresh session.
- With `base_drain_per_sec` temporarily raised in a debug build, the campfire light radius
  and brightness visibly shrink with the bar and go to zero at `0 / 100`.
- No GX FIFO corruption (`Unknown Opcode`) in the Dolphin log — the 3D path still uses
  `normalmode = true` and `GRRLIB_2dMode()` only after the 3D draws.
