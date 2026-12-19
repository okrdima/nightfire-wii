# Contract: Platform Interface (`src/platform/`)

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18
**Scope**: Everything that touches Wii hardware lives here. The platform layer is the only
code allowed to include `gccore.h`, `wiiuse/wpad.h`, `grrlib.h`, `ogc*`, or call
`VIDEO_*`/`GX*`/`WPAD_*`/`GRRLIB_*` functions. API names below were verified against the
installed headers (`/opt/devkitpro/libogc/include/wiiuse/wpad.h`,
`/opt/devkitpro/portlibs/wii/include/grrlib/GRRLIB__lib.h`).

**Direction of dependencies**: platform → core (includes core headers, calls core API).
Never core → platform. All cross-boundary data is plain structs ([core-api.md](./core-api.md)).

---

## `main.c` — entry point & frame loop

Boot sequence (exact order):

1. `VIDEO_Init()`, `set_gxrmode(&gxrmode)` if used, `GRRLIB_Init()`.
2. `WPAD_Init(0)`; `WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR)`.
3. `GRRLIB_Camera3dSettings(...)` + `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, false)` —
   texture/normal modes off for M1 (no assets, no normal maps).
4. `elephant_state_init(&elephant, world_seed)` and `goldfish_ctx_init(&goldfish)`
   (seed: fixed constant in M1; deterministic per SC-003).
5. Frame loop:
   - `VIDEO_WaitVSync()` paces the frame.
   - Accumulate elapsed vsyncs; run `sim_tick(&elephant, &goldfish, &input)` 1..`MAX_CATCHUP_TICKS`
     (4) times; if the accumulator still exceeds the clamp, drop surplus and mark overrun.
   - `goldfish_record_frame(&goldfish, ticks_run, overrun)`.
   - `platform_render_frame(&goldfish)` (below).
   - Exit condition: `buttons_held & WPAD_BUTTON_HOME` → break to cleanup.
6. Cleanup: `GRRLIB_Exit()`, `VIDEO_Quit()` (mirrors existing placeholder ordering).

Rules: no simulation math in this file (movement/deadzone/aim math belongs to core so it is
host-testable); no allocation inside the loop; all state is a static/stack instance (Wii
homebrew convention, no heap in frame path).

## `platform_input.h/.c` — WPAD → `SimInput`

```c
/* Poll all pads once and fill `out`. Pure translation; no gameplay logic. */
void platform_input_poll(SimInput *out);
```

Implementation contract:

| Source | Target field | Rule |
|---|---|---|
| `WPAD_ScanPads()` | — | call once per frame before reading `WPAD_Data(0)` |
| `WPAD_Data(0)->exp.nunchuk.js.pos` (s16, 0–1023, rest ≈512) | `move_x`, `move_z` | `(pos - 512) / 512.0f`, clamped [-1,1]; **no deadzone here** (core owns it, research D7) |
| `WPAD_Data(0)->exp.type != WPAD_EXP_NUNCHUK` | `move_x`, `move_z` | emit zeros — never crash or hang when Nunchuk missing (spec edge case) |
| `WPAD_Data(0)->ir.valid` | `aim_valid` | direct copy of the bounded-position valid flag |
| `WPAD_Data(0)->ir.x`, `ir.y` | `aim_screen_x/y` | copy only when `valid`; previous values otherwise |
| `WPAD_ButtonsHeld(0)` / `WPAD_ButtonsDown(0)` | `buttons_held`, `buttons_down` | direct copy (Home-exit handled in `main.c`) |

Nunchuk stick axes: `js.pos.x` → `move_x`, `js.pos.y` → `move_z`. Raw calibration fields
(`js.center/min/max`) may be used to improve normalization later; the 0–1023/512 mapping is
the M1 contract.

## `platform_render.h/.c` — GRRLIB 3D scene

```c
/* Render one frame from the (read-only) goldfish context. */
void platform_render_frame(const GoldfishContext *gc);
```

Frame contract (research D9, all calls verified in `GRRLIB__lib.h`):

1. `GRRLIB_SetBackgroundColour` — dark night palette, set once at boot (documented here,
   executed in `main.c` boot; render keeps per-frame state minimal).
2. `GRRLIB_Camera3dSettings(camx, camy, camz, 0, 1, 0, px, 0.5, pz)` — chase camera:
   fixed offset behind/above `player.pos_*` from `gc`, looking at the player.
3. Lights: `GRRLIB_SetLightAmbient(col)` + `GRRLIB_SetLightDiff(0, ...)` positioned at the
   campfire origin (0,1,0). M2's fuel-driven intensity change is a one-line edit here.
4. Ground: `GRRLIB_DrawTessPanel(60.0f, 1.0f, 60.0f, 1.0f, true, col)` at y=0 (2 quads).
5. Player: `GRRLIB_ObjectView(px, 0.5f, pz, 0.0f, yaw, 0.0f, 1,1,1)` +
   `GRRLIB_DrawCube(1.0f, true, col)` (FR: "player cube renders on the ground plane").
6. `GRRLIB_Render()` presents; the render function never calls `GRRLIB_Render` itself in
   M1 — `main.c` owns the single present point per frame (order fixed above).

Rules: read-only on `GoldfishContext` (const pointer); no WPAD calls; no state mutation
outside GRRLIB internals; all geometry from GRRLIB primitives, so no hand-rolled vertex
buffers → the 32-byte-alignment/`DCFlushRange` rule (`.agents/rules/wii-hardware.md`) is
discharged by GRRLIB in M1 and only becomes a platform obligation when custom buffers land
(M4+).

---

## Boundary conformance checklist

- [ ] `grep -rn "gccore\|wiiuse\|grrlib\|ogc" src/core/` → no hits (also `make check-boundary`).
- [ ] `grep -rn "malloc\|calloc\|realloc\|free(" src/core/ src/platform/` → no hits in frame path.
- [ ] Core compiles and passes tests with zero devkitpro includes (make test).
- [ ] `.dol` links with only allowed libs (existing Makefile LIBS line).
- [ ] Missing Nunchuk: game keeps ticking with zero move input, no crash.
- [ ] Home button exits cleanly through `GRRLIB_Exit`/`VIDEO_Quit`.