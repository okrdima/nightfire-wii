# Platform Interface Contract: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Scope**: `src/platform/platform_render.*`, `platform_models.*`,
`platform_ui.*`, `platform_audio.c`/`platform_audio_pcm.h`, `platform_capture.c`,
`main.c` hook (if needed), and `Makefile` diagnostic targets.

This contract layers on top of
`specs/008-reference-art-upgrade/contracts/platform-interface.md`,
`specs/007-visual-identity-pass/contracts/platform-interface.md` and the M6
platform contract. All prior contracts remain in force unless explicitly
extended below. Every platform module reads `ElephantState`/`GoldfishContext`
through `const` pointers, never writes EGM state, never calls heap allocation
(`malloc`/`calloc`/`realloc`/`free`), and never reads a wall clock or `CoreRng`
for presentation. Presentation derives solely from read-only EGM, fixed
constants, and `anim_tick`/`visual_hash*`.

The six images in `assets/inspirations/*.jpeg` remain aesthetic-only: never
loaded, shipped, copied, or referenced by runtime/build code.

---

## 1. Read-Only Presentation Rules

- `platform_render_frame(const ElephantState *es, const GoldfishContext *gc,
  ...)` and all models helpers take `const` EGM pointers; no casts removing
  `const` to mutate.
- No new persistent save fields; no save codec changes.
- No runtime texture/model/audio loading; no heap; no dynamic vertex/index
  buffers. All geometry remains deterministic fixed-count procedural GX
  emission from `platform_mesh` primitives with compile-time/fixed loop
  bounds. `CoreRng` is not called in `src/platform/`.
- Two hardware lights remain unchanged: `GX_LIGHT0` campfire, `GX_LIGHT1`
  player lantern. Lantern stays strictly subordinate to a lit campfire
  (existing clamp/fraction rules) and off (`black`) on menu/invalid states.
  No third light; no post-processing/HDR/shader.
- 4:3 640×480 layout preserved; no new screens, menu items, control actions,
  or labels; existing screens/strings/item counts/controls/flow preserved.
- Fallback path (texture/UI unavailable) remains playable and uses its
  existing primitive `POS+CLR0` overlay path; new textured UI helpers are
  never invoked in fallback.

---

## 2. Ember-Lit UI Skin (`platform_render.c`, `platform_ui.c`)

### 2.1 Visual Language

One cohesive pixel-interface language across mode select, HUD, pause,
game-over and feedback:

| Element | Style |
|---------|-------|
| Panel/card/row fill | `visual_color(VISUAL_ROLE_UI_PANEL)` (dark blue-black) |
| Unselected border | `visual_color(VISUAL_ROLE_UI_PANEL_EDGE)` (warm ember edge, new role) |
| Selected border / left focus bar | `visual_color(VISUAL_ROLE_UI_ACCENT)` |
| Inner accent strip / corner ticks | Solid 2D quads in the existing `POS+CLR0+TEX0` `platform_ui` pass (2px top accent strip or small corner ticks; deterministic, static) |
| Title hierarchy | Menu title scale 4; pause/game-over titles scale 3; primary values/labels scale 2; descriptions/hints scale 1 muted |
| Text colors | Cream `UI_CREAM` primary; `UI_ACCENT` for selection/emphasis/record/urgent feedback; `PLATFORM_OVERLAY_MUTED_COLOR` for descriptions/hints |
| Selection cue | Accent border + accent left bar (6 px menu cards, 4 px pause/game-over rows) + accent primary label; unselected rows cream on panel with `UI_PANEL_EDGE` border |
| Spacing | Existing 4:3 card/row/panel geometry aligned; text centered/aligned consistently; no clipping at max strings |

Rules:
- Styling is static/deterministic (no wall clock/random). If any accent pulse
  is added it may use `anim_tick` only (which freezes on pause/game-over via
  existing `platform_render_tick` behavior); static styling is sufficient.
- `platform_ui` primitive signatures and behavior are preserved:
  `platform_ui_init/ready/shutdown/begin/end/text/text_width/panel/bar/
  compass/vignette`. `platform_ui_panel` remains fill + 1px border; extra
  accent bars/strips/ticks are drawn via solid panels (white 1×1 texture) in
  the same pass. No new texture atlas/font; pixel font identity preserved.
- Existing labels/item counts/control strings preserved:
  - Menu title `"NIGHT FIRE"`, subtitle `"SELECT MODE"`, three mode cards
    with existing `game_mode_info()->name`/`description` and
    `hud_format_best` string, hint `"D-Pad: Select   A: Start"`.
  - Pause title `"PAUSED"`, four existing `game_flow_pause_item_label(i)`
    labels, hint added `"D-Pad: Select   A: Confirm"`.
  - Game-over title `"GAME OVER"`, existing TIME/MODE/BEST/NEW RECORD! rows,
    two existing `game_flow_gameover_item_label(i)` labels, hint added
    `"D-Pad: Select   A: Confirm"`.
- Fallback menu/pause/game-over primitives are **unchanged** (same
  geometry/colors as M8).

### 2.2 Current-Mode Indicator

Always derive mode text from `game_mode_info(es->mode)->name` (never
`gc->flow.mode_index`, never hardcoded mode names); invalid mode falls back
to Survival via `game_mode_info`. Text renders on all three textured
surfaces:

| Screen | Text/position | Style |
|--------|---------------|-------|
| PLAYING HUD | `MODE: <name>` at `x=16, y=16` (top-left) | scale 2, cream/amber accent; longest `MODE: HARDCORE` fits left of fuel bar (x≤184 < bar left 200) |
| PAUSED | `MODE: <name>` centered under title at `y=168` | scale 2, cream/muted; pause geometry adjusted: `PAUSE_TITLE_Y 136`, `PAUSE_MODE_Y 168` |
| GAME_OVER | existing `MODE` row value = `info->name` | scale 2, cream in value column (existing rows restyled) |

Mode text updates automatically after selection/restart/mode change because
it reads `es->mode` read-only each frame. All three modes (`SURVIVAL`,
`CHILL`, `HARDCORE`) must be identifiable in HUD/pause/game-over captures.

### 2.3 Screen Layout Pins (640×480, textured path)

| Surface | Element | Position/size |
|---------|---------|---------------|
| Menu | Panel | `x=120, y=72, w=400, h=336` |
| Menu | Title `"NIGHT FIRE"` | centered, `y=92`, scale 4 cream |
| Menu | Subtitle `"SELECT MODE"` | centered, `y=132`, scale 1 muted |
| Menu | Cards (3) | `x=150, y=148 + m*82, w=340, h=72`; border `UI_ACCENT` selected / `UI_PANEL_EDGE` else; selected 6 px left accent bar; name scale 2 (`cx+24, cy+10`, accent if selected else cream); description scale 1 muted (`cx+24, cy+34`); best scale 1 cream (`cx+24, cy+52`) |
| Menu | Hint | centered, `y=436`, scale 1 muted: `"D-Pad: Select   A: Start"` |
| Pause | Dim full-screen panel | `0,0,640,480`, `PLATFORM_OVERLAY_DIM_COLOR` |
| Pause | Panel | `x=170, y=120, w=300, h=240`; ember skin |
| Pause | Title `"PAUSED"` | centered, `y=136`, scale 3 cream |
| Pause | `MODE: <name>` | centered, `y=168`, scale 2 cream/muted |
| Pause | Four item rows | `row_x=190, row_w=260, y=192 + i*34, h=28` (i.e. `PAUSE_ITEM_Y0 196` minus 4); selected accent border/4px left bar/accent label; label scale 2 centered |
| Pause | Hint | centered, `y=338`, scale 1 muted: `"D-Pad: Select   A: Confirm"` |
| Game-over | Dim full-screen panel | `0,0,640,480`, `PLATFORM_OVERLAY_DIM_COLOR` |
| Game-over | Panel | `x=150, y=84, w=340, h=312` (extended from M8 `y=100,h=280` to fit hint); ember skin |
| Game-over | Title `"GAME OVER"` | centered, `y=128`, scale 3 cream |
| Game-over | Rows | `label_x=174`, `value_x=300`; TIME `y=176`, MODE `y=210` (value=name), BEST `y=244`; NEW RECORD! centered `y=280` scale 2 accent if flag; M8 rows retained |
| Game-over | Two item rows | `row_x=170, row_w=300, y=312 + i*34, h=28` (from `OVER_ITEM_Y0 316` minus 4), gap 34; selected accent border/4 px left bar/accent label; label scale 2 |
| Game-over | Hint | centered, `y=380`, scale 1 muted: `"D-Pad: Select   A: Confirm"` |

All positions stay inside 4:3 bounds and within panel bounds. Exact final
geometry is verified by M9 UI captures (including max-length mode/description
strings).

### 2.4 HUD Layout and Feedback

| Element | Position/style |
|---------|----------------|
| Mode indicator | `(16, 16)`, scale 2: `"MODE: <name>"` |
| Fuel bar | bordered track/fill: outer border `UI_PANEL_EDGE`/`UI_ACCENT` around `PLATFORM_HUD_FUEL_BAR_X=200, Y=18, W=240, H=14`; warm fill `UI_ACCENT`/`FIRE_AMBER`; track `UI_TRACK` |
| Fuel value | centered over bar (`x = 200 + (240 - width)/2`), `y=4`, scale 1 cream |
| Timer | right-aligned to `UI_RIGHT_X=624`, `y=16`, scale 1 cream |
| Best | right-aligned to `624`, `y=30`, scale 1 cream |
| Carried wood | bottom-left: caption `"WOOD"` at `(16, 434)` scale 1 muted; `snap.carried_text` at `(16, 448)` scale 1 cream (warm highlight while pickup flash active) |
| Compass | centered `cx=320, cy=432, size=10`; near radius 8.0, far radius 18.0; existing `visual_compass`/`platform_ui_compass` |
| Prompt slot | centered `cx=320`, `y=392`, scale 2; text from `wood_interact_target` prompt (`"A: PICK UP"`, `"A: STOKE"`, `"CARRY FULL"`); hidden when prompt NULL; color cream/accent warning for `CARRY FULL` |
| Feedback slot | centered `cx=320`, `y=366`, scale 2; shows at most one string with priority `STOLEN!` (accent/urgent) > `STOKED` (accent) > `+1 WOOD` (cream/accent), based on non-zero `FeedbackState` flash timers; hidden when all zero |

- `hud_snapshot_build_gc` and existing HUD text formatters remain the source
  of fuel/timer/best/carried strings; no gameplay arithmetic in platform.
- All prompt/feedback strings are static platform presentation strings
  matching the core target contract (`contracts/core-api.md` §6); feedback
  timers are read-only `gc->feedback.*`.
- Prompt/feedback never overlap compass (top at ~422), carried readout
  (bottom-left), top HUD rows, or each other.
- HUD is drawn only on PLAYING; pause/game-over overlays replace it per
  existing flow.

---

## 3. Fallback Path (Unchanged)

When textures/pixel UI are unavailable (`platform_render_init()` failure or
diagnostic `NF_FORCE_FALLBACK`), the renderer keeps:

- Flat-color scene (ground tess panel, campfire blocks, decor blocks, flat
  props/hero/enemies/sparks) with palette colors; new decor kinds are handled
  safely (simple flat palette blocks or deterministic skip — no crash, no
  uninitialized colors).
- Existing primitive HUD fuel bar at `PLATFORM_HUD_X=24, Y=24` with
  `PLATFORM_HUD_BAR_W=240, H=12`, bg `HUD_BAR_BG 0x1A1A1AFF`, fill
  `HUD_BAR_FILL 0xF2E6C8FF`, and existing primitive menu/pause/game-over
  overlays built with `draw_rect_2d`/`POS+CLR0` only.
- No ember skin, mode label, prompt/feedback slot or pickable glint is
  required on fallback; the game remains playable and readable via the
  existing HUD/overlays. Fallback never invokes textured `platform_ui_*`
  drawing helpers.

---

## 4. Scene Models, Decor and Pickable Cues (`platform_models.*`)

### 4.1 Signatures

```c
/* M9: props now also reads read-only gc for range-target highlight/cue. */
void platform_models_props(PlatformDrawCtx *ctx, const ElephantState *es,
                           const GoldfishContext *gc);
```

All other `platform_models` signatures remain unchanged:
`platform_models_player_lamp_world`, `campfire_opaque`, `decor_opaque`,
`hero_opaque(ctx, es, gc)`, `enemies_opaque`, `campfire_smoke`,
`campfire_additive`, `decor_glows`, `hero_glow`, `enemy_eyes`, `sparks`.
`PlatformDrawCtx` remains read-only presentation context (camera basis,
`bound_tex`, `textured`, `walk_phase`, `anim_tick`, player pos); no EGM
writes.

### 4.2 New Decor Models (`platform_models_decor_opaque`)

- **`DECOR_RIDGE`**: large dark layered conifer/ridge silhouettes using
  `VISUAL_ROLE_FOREST_RIDGE` (fog-faded), drawn at the ridge instance
  position/scale inside `[0.98,1.35]*half`; fixed-count faceted tiers/trunks
  (stacked cone/frustum tiers, deterministic hash variation from
  `d->variant`/index) and fixed loop bounds. No glow pass.
- **`DECOR_FERN`**: low understory fern clump using
  `VISUAL_ROLE_UNDERSTORY` / misted pine tones; fixed count of angled blade
  fins/frustums driven by `d->variant` (fixed upper bound), small footprint so
  inner-band placement stays clear of lanes. No glow pass.
- Existing 7 kinds keep their M8 models and palette behavior; decor draw
  loops stay bounded by `MAX_DECOR`; default switch case ignores unknown
  kinds safely.
- Decor does not participate in `decor_glows` unless `DECOR_LANTERN`
  (unchanged cap/glow).

### 4.3 Pickable Cue vs Decoration

- `platform_models_props(ctx, es, gc)` renders every active `StaticProp`
  pickable with a consistent readable cue distinct from decor:
  - body faceting tinted with wood roles;
  - pale cut ends using `VISUAL_ROLE_PICKUP_CUE` (bright, readable);
  - a small deterministic warm ember glint billboard above the prop, pulsing
    from `ctx->anim_tick` via `visual_flicker01`/`visual_hash*` (fixed one
    billboard per active prop, additive pass), always present while active.
- Decorative fallen logs/bark/grass/rocks/ferns/ridge keep dark bark/stone/
  green roles; they never use the pale cut-end cue or glint billboard.
- **Range target highlight**: read-only `wood_interact_target(es, gc,
  player_x, player_z, &target)` selects the current target. If target is
  `WOOD_ACTION_PICKUP` or `WOOD_ACTION_STOKE`, render one larger deterministic
  pulsing highlight ring/glow at the target position (warm amber; for STOKE
  a warm campfire ring pulse) using `anim_tick`; if action is NONE with a
  valid `prop_index` (`CARRY FULL`), still highlight the prop target (no
  action prompt implies unavailable) but no stoke ring. Highlight draw count
  is at most one target; no heap; read-only. Prompt text itself is drawn by
  the UI layer (textured path) from the same helper result; fallback does not
  draw textured cue/highlight and remains playable with flat props.
- Target highlight and pickable glints never occlude HUD/UI or enemies
  unfairly; they are additive and depth-tested/depth-write-off per M8
  additive pass rules.

### 4.4 Carried Bundle Presentation

`hero_draw_bundle` continues to derive stick count read-only each frame from
`visual_bundle_sticks(gc->carried_count, es->balance.carry_limit)` (M9 formula
in `contracts/core-api.md` §7) and `gc->carried_kinds[]` for LIFO/tint:
- `0` sticks → bundle fully hidden (no geometry, no glow).
- Default limit 3 → exact 0/1/2/3 visible sticks; limits ≤4 exact; limits >4
  proportional 1..4.
- 1–4 sticks form a readable growing bundle visible from gameplay chase and
  close-up cameras, clear of facing/lantern, with pale cut-end accents
  (`VISUAL_ROLE_PICKUP_CUE`) and per-kind body tint.
- Updates automatically after pickup/stoke/theft/restart/mode change; no
  cached stick count or extra EGM field.

---

## 5. Atmosphere, Lighting, Composition and Framing (`platform_render.c`)

### 5.1 Constants (platform-only, deterministic)

| Constant/area | M8 | M9 target |
|---------------|----|-----------|
| Fog range | `FOG_START_DIST 14.0f`, `FOG_END_DIST 44.0f` | `FOG_START_DIST 12.0f`, `FOG_END_DIST 38.0f` |
| Fog/clear/ambient | `NIGHT_VOID` fog; `AMBIENT_NIGHT` ambient; bg `0x06/0x09/0x14` | deeper cool fog (scale `NIGHT_VOID`/bg toward `0x05/0x08/0x12` clear + cool fog), ambient scaled ~`190q8` of `AMBIENT_NIGHT`; final values in evidence |
| Campfire diffuse/gain | `DIFFUSE_LIGHT 0xFFA85AFF`, `CAMPFIRE_LIGHT_GAIN 0.82f` | warmer/stronger orange-amber diffuse ~`0xFFB066FF`, gain ~`0.90f` (empirical clip check may settle gain in `0.86–0.90`, final in evidence) |
| Flicker | salt unchanged, min `0.90f` | unchanged |
| Player lantern | radius 6.5, frac 0.55, min 0.94, clamp below campfire, off on menu | unchanged (strict subordination) |
| Campfire counts | stones 12, logs 5, flame layers 4, embers 24, smoke 10 | embers **32**, smoke **12**; stones/logs/flame layers/glow/halo retained and scaled by read-only `campfire_light.intensity` |
| Visual ground | ±30 playable ground extent | visual ground/backdrop extended to ≈±44 (`PLATFORM_GROUND_VISUAL_HALF_EXTENT 44.0f`) to seat ridge bases; playable `world_half_size=30` unchanged; fixed deterministic ground grid/quads |
| Camera framing | menu orbit radius 11, height 5.5, look 1.5, shift 6.4; gameplay height 8, back 12, look 0.5, smoothing 31q8; showcase hero 150/60, enemy 420/30, campfire 540/60 | varied intentional framing: menu orbit lower/closer diorama (~radius 10.2, height 4.7, look 1.35, shift 6.0); gameplay chase closer/lower (~height 7.2, back 10.8, look 0.65, smoothing 31q8); retain M8 showcase windows (`HERO 150/60`, `ENEMY 420/30`, `CAMPFIRE 540/60`) and add wider campfire/forest window after tick 600 (e.g. `START 600`, `SPAN 90`, radius ~7.8, height ~3.4, look 1.2) |

Rules:
- Only two lights; campfire remains the brightest warm anchor across normal
  and low fuel (scaled by fuel-derived intensity); low fuel dims flames/glow/
  embers/smoke coherently with no bright bloom.
- Ground/backdrop beyond playable bounds is visual only; no collision/
  gameplay/spawn/fuel/telemetry change; ridge bases grounded on extended
  ground.
- Camera/framing changes are deterministic and derive from `anim_tick` +
  read-only player position; smoothing stays deterministic; no clipping into
  ground/decor and no occlusion of center/lanes in gameplay.
- Performance: fixed counts bounded; if Wii frame pressure appears, degrade
  presentation only in this order: decor target 180→148→120 (keep outer
  ring), smoke 12→8, embers 32→24, ridge count 24→16, glow layers; never
  drop gameplay enemies/pickups/HUD. Re-verify determinism/readability after
  any degradation.

---

## 6. Rendering Pass Order (preserved + extended)

Textured 3D pass order remains M8:
1. Opaque: ground (extended visual extent), campfire, decor (incl. ridge/
   fern), then gameplay props (`platform_models_props(ctx, es, gc)`), hero
   (bundle), enemies.
2. Smoke alpha pass (`campfire_smoke`, count 12).
3. Additive pass: campfire additive (embers 24→32, flame/glow), decor glows,
   pickable glints + target highlight (from models/props), hero glow, enemy
   eyes, sparks.
4. 2D UI pass (`platform_ui_begin/.../end`) for textured overlays; fog and
   3D lighting disabled during 2D pass as before.

Fallback pass order unchanged; no mixed `POS+CLR0+TEX0` and `POS+CLR0` vertex
formats within a GX Begin pass (M7/M6 guarantee).

---

## 7. Audio (`platform_audio.c`, `platform_audio_pcm.h`)

- Append `AUDIO_CUE_THEFT` (value 4, `AUDIO_CUE_COUNT == 5`) per
  `contracts/core-api.md` §10. Existing cue values 0..3 and their voices/
  loops/intensities/mappings are unchanged.
- Add a seventh static voice in `platform_audio.c` mapped to baked read-only
  `g_pcm_theft` from `assets/audio/theft.wav` (distinct short one-shot cue,
  clearly different from the continuous proximity hiss). `nf_play_cue` switch
  handles `AUDIO_CUE_THEFT`; `AUDIO_CUE_COUNT` sized arrays updated.
- `tools/wav2c.c` fixed `SOUNDS[]` table gains the theft entry; `make pcm`
  regenerates `platform_audio_pcm.h` deterministically from
  `$(wildcard assets/audio/*.wav)`; checked in. Baker uses existing edge-fade
  chain and read-only `const` arrays (no runtime synthesis, no heap).
- Audio update still consumes `gc->audio` bed + `audio_events_after` ring
  read-only; theft cue plays once per successful theft event.
- If audio init fails, all calls no-op gracefully as before.

Provenance/credits: see `contracts/visual-assets.md` §4.

---

## 8. Diagnostic Capture Builds and Capture Scripts

### 8.1 Makefile targets (diagnostic only; shipping untouched)

| Target | Build dir / output | Defines | Purpose |
|--------|--------------------|---------|---------|
| `make all` | `build/nightfire_wii.dol` | none | Shipping; no capture/fallback code |
| `make capture` | `build-capture/nightfire_wii_capture.dol` | `-DNF_CAPTURE` | Existing deterministic timeline preserved (tick mapping re-verified after balance changes) |
| `make capture-showcase` | `build-showcase/nightfire_wii_showcase.dol` | `-DNF_CAPTURE -DNF_CAPTURE_SHOWCASE` | Existing showcase camera windows + new post-600 forest framing window |
| `make capture-m9` | `build-m9/nightfire_wii_m9.dol` (isolated) | `-DNF_CAPTURE -DNF_CAPTURE_M9` | Extended pure tick→input M9 evidence timeline |
| `make capture-fallback` | `build-fallback/nightfire_wii_fallback.dol` (isolated) | `-DNF_CAPTURE -DNF_FORCE_FALLBACK` | Deterministic forced primitive fallback (texture/UI/font init failure path) |

- `Makefile clean` removes all build dirs including `build-m9`,
  `build-fallback` in both devkit and host branch; help text lists new
  targets. Diagnostic builds use separate build dirs so shipping/capture
  objects are never mixed.
- `NF_CAPTURE_M9` and `NF_FORCE_FALLBACK` are compiled out of shipping
  (`make all`) and must not alter shipping input/timing/render/audio.
- `NF_FORCE_FALLBACK` causes `platform_render_init()` (or texture/UI init
  guards) to take the existing projection/primitive fallback path
  deterministically, without changing save/audio/simulation behavior.

### 8.2 Script Rules

- `platform_capture_input(u64 tick, SimInput *out)` remains a pure function
  of tick: initializes full `SimInput`, sets scripted movement/aim/buttons
  only at fixed tick windows; never writes EGM state or reads EGM; repeated
  cold boots produce identical frames.
- `NF_CAPTURE_M9` script extends standard timeline coverage to produce:
  mode-select cards/all modes, pickup to 1 and carry limit (bundle 0/1/limit),
  stoke with feedback, near/far fire at normal/low fuel, enemy theft feedback,
  pause, game-over, restart/mode change (all-mode HUD/pause/game-over).
  Exact tick constants are pinned in `platform_capture.c` and recorded in
  `evidence.md` once verified in Dolphin.
- Standard `capture` timeline remains backward-compatible; if balance timing
  changes game-over frame windows, capture evidence records the new frame
  map (no shipping input change).
- Showcase `capture-showcase` keeps M8 windows (frames 150–210 hero,
  420–450 enemy, 540–600 campfire) and adds a wider campfire/forest window
  after tick 600.
- Captures must not mutate EGM directly to fabricate states; they must go
  through real `sim_tick` gameplay/flow.

---

## 9. Build/Test/Validation Notes

- `main.c` boot/render loop stays unchanged except if passing read-only
  `gc` into extended model callers is needed inside renderer (no logic
  changes). Shipping input/logic untouched.
- Host target (`make test`) must still compile without devkitPro; platform
  files are not compiled by host tests. Boundary guards remain 3/3.
- Wii build (`make all`) validates platform compile/link with new cue/voice/
  UI/models; `make capture`, `capture-showcase`, `capture-m9`,
  `capture-fallback` validate diagnostic builds.
- Full validation matrix, capture list, evidence template and real-Wii
  pending/pass status are in [../quickstart.md](../quickstart.md).
