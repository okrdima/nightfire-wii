# Research: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Date**: 2026-12-28
**Status**: Complete

This document records the technical/design decisions for M9. It builds on the
accepted M8 implementation and its contracts
(`specs/008-reference-art-upgrade/`), which remain in force unless explicitly
extended or superseded below. The six images in `assets/inspirations/*.jpeg`
remain aesthetic reference only — never loaded, shipped, or copied.

---

## D1. Gap review first; presentation-only visual composition

**Decision**: Stage 1 opens with `gap-review.md`, a side-by-side review of the
M8 accepted captures (`specs/008-reference-art-upgrade/captures/s2_*`) against
all six inspiration references, prioritized across six categories: silhouette
density, fire contrast, composition/framing, background depth, environment
detail, and UI integration. Each gap gets a target outcome and a final status
(`resolved` with capture reference or `deferred` with rationale).

Visual changes stay presentation-only:
- Extend `decor_layout` with deterministic depth layers and understory.
- Extend `visual_theme` with four roles.
- Tune platform-only light/fog/glow/ember/smoke/camera constants and models.

**Rationale**: FR-079/SC-047 require a documented gap closure; starting with
the comparison keeps M9 scope tied to observable capture differences rather
than unbounded art churn. Pure decor rules stay host-testable and
deterministic; no EGM/gameplay drift.

**Alternatives considered**:
- *Add post-processing shader/tone mapping*: rejected; fixed-function GX path
  is proven at 60 Hz and custom TEV/post-processing is high-risk.
- *Load reference images or derived textures*: forbidden by FR-083/SC-054.
- *Add foreground decor inside the playable clearing*: rejected; violates
  open-lane readability and risks camera occlusion.

---

## D2. Layered forest composition and decor extension

**Decision**: Extend `DecorKind` with `DECOR_FERN` and `DECOR_RIDGE`, and
grow capacities to `MAX_DECOR 192`, `DECOR_TARGET_COUNT 180`, with four
placement phases:

1. **Outer pine ring** — existing 48 `DECOR_PINE` in radius
   `0.68..0.94 * half` (unchanged sector/jitter method).
2. **Mid pine wall** — 36 `DECOR_PINE` in radius `0.42..0.68 * half`
   (~12.6–20.4 for half=30), varied scale/height, with deterministic
   angular lane gaps (four cardinal/diagonal clear lanes) so gameplay routes
   remain readable; same bounds/keep-out/prop-clearance/spacing rules.
3. **Distant ridge backdrop** — 24 `DECOR_RIDGE` at radius
   `0.98..1.35 * half`, large dark layered conifer/ridge silhouettes,
   deterministically hash-varied; exempt from playable bounds (allowed up to
   `1.35 * half` plus bounds margin), no prop/keep-out interaction, ridge
   pair spacing `>= 3.0`.
4. **Mixed scatter** — remaining up to 72 entries: outer band (pines,
   bushes, rocks, fallen logs, grass, ferns, mushrooms, lanterns cap 4),
   mid band (bushes, rocks, fallen logs, grass, ferns, mushrooms, lanterns),
   inner band (`r < 0.38 * half`: grass, ferns, mushrooms, low rocks only).

Bounds/keep-out/clearance/spacing invariants for non-ridge kinds remain
unchanged (`half-1`, `6.0`, `2.5`, `1.6`). Byte-identical for identical
`(world_seed, half, props, cap)`; different seeds vary deterministically.
Ridge geometry is presentation-only across the extended visual ground
backdrop; it never touches gameplay collision/spawns/fuel/telemetry.

**Rationale**: Three readable depth layers (near/mid pines + understory,
mid pine wall, far ridge) directly address the sparse-arena gap while keeping
the playable center open. 180 entries is a modest +25% over M8's 144, bounded
and fixed-count. Adding lane gaps prevents new mid pines from walling off
routes.

**Alternatives considered**:
- *Camera-attached foreground silhouettes*: rejected; screen-locked scenery
  looks artificial in free movement and can obscure gameplay.
- *New mesh cache/heap arrays*: forbidden by boundary guard 2 / M8 contract.
- *Grow decor to 300+*: rejected for Wii frame safety and readability.

---

## D3. Atmosphere, lighting and framing tuning (platform-only)

**Decision**: Keep two hardware lights (`GX_LIGHT0` campfire, `GX_LIGHT1`
player lantern) and the lantern subordination/menu-off rules. Tune only
platform constants and model passes:
- Deeper cool night: cooler/darker ambient, fog start/end pulled closer
  (target `FOG_START_DIST 12.0f`, `FOG_END_DIST 38.0f`), darker cool fog/clear
  color, stronger warm campfire diffuse/gain for orange/amber pool.
- Richer campfire atmosphere: increase embers (24→32), smoke (10→12), keep
  layered flame cutouts/halo, add warm under-glow/ground pool emphasis;
  scale all by read-only `gc->campfire_light.intensity` so low fuel dims
  coherently and campfire stays the brightest anchor.
- Richer facet separation: keep per-face shade, slightly increase warm/cool
  contrast; materials for ridge/fern use new palette roles.
- Vary framing intentionally: menu orbit gets lower/closer diorama
  composition; gameplay chase camera slightly closer/lower with existing
  smoothing; showcase windows retain M8 hero/enemy/campfire turnarounds and
  add a wider campfire/forest framing window after 600; exact constants
  pinned in contract/evidence, verified clip-free empirically.
- Extended visual ground/backdrop beyond playable ±30 to seat ridge bases
  (visual only; gameplay `world_half_size` stays 30).

**Rationale**: The M8 evidence noted remaining mood gap: night still reads
lighter/sparser and firelight could be richer. Closer fog + stronger warm
gain + denser layers close the gap within proven fixed-function limits.

**Alternatives considered**:
- *Bloom/HDR shadows*: unavailable on this pipeline and out of scope.
- *Third light or lantern boost*: rejected; violates two-light/subordination
  contract and risks washing out pickups/HUD.
- *Deferred low-res render target*: remains out of scope.

---

## D4. Cohesive ember-lit UI skin and friendlier hierarchy

**Decision**: Restyle all textured UI screens into one visual language using
existing pixel font/panel primitives plus one new role
`VISUAL_ROLE_UI_PANEL_EDGE`:
- Panels: dark blue-black fill (`UI_PANEL`), warm ember border
  (`UI_PANEL_EDGE` unselected / `UI_ACCENT` selected), inner top accent strip
  or corner ticks drawn as solid quads in the existing 2D POS+CLR0+TEX0 path.
- Selection/focus: accent left bar + accent border + accent label for the
  selected card/row; unselected rows remain cream on dark with muted border;
  clear spacing and alignment.
- Typography hierarchy: title (menu scale 4, pause/game-over scale 3),
  values/primary labels scale 2, descriptions/hints scale 1 muted, accents
  reserved for selection/emphasis/record/urgent feedback. All text continues
  to come from existing data/formatters (`game_mode_info`,
  `game_flow_*_label`, `HudSnapshot`, new documented presentation labels).
- HUD polish: mode label top-left, bordered fuel bar with warm fill, timer and
  best top-right, carried wood bottom-left with a `WOOD` caption, compass
  bottom-center, prompt/feedback slots centered above compass; no overlap
  with scene action or edges.
- Pause/game-over: matching panel treatment, mode line on pause, existing
  game-over time/mode/best/record rows, control hint line
  (`D-Pad: Select   A: Confirm`) without changing labels/item counts/flow.
- Menu: keep title `NIGHT FIRE`, subtitle `SELECT MODE`, three cards with
  existing name/description/best strings, hint `D-Pad: Select   A: Start`;
  improve card border/selection treatment only.
- Determinism: static styling (no wall clock); if any accent animation uses
  `anim_tick`, it freezes on pause/game-over automatically and repeats
  identically per tick. Fallback primitive HUD remains unchanged/playable and
  never invokes new textured UI helpers.

**Rationale**: FR-084/085/086/090 need cohesion, readability, and preserved
4:3 flow/labels. Reusing `platform_ui_panel/text/bar` with a small shared
ember-panel helper keeps the 2D pipeline and fallback untouched.

**Alternatives considered**:
- *New bitmap UI atlas/font*: unnecessary; pixel font identity must remain.
- *New screens/settings/menu items*: explicitly out of scope.
- *Animated shine/particles in UI*: risks determinism/perf and legibility;
  static accent styling is sufficient.

---

## D5. Current-mode indicator

**Decision**: Render `MODE: <name>` (from `game_mode_info(es->mode)->name`,
never hardcoded mode strings) in:
- gameplay HUD top-left (`x=16, y=16`, scale 2, cream with accent prefix or
  underline);
- pause overlay under `PAUSED` (scale 2, cream/muted; pause geometry adjusted
  to `PAUSE_TITLE_Y 136`, `PAUSE_MODE_Y 168` to fit);
- game-over existing `MODE` row (already `info->name`; keep, restyle).

Invalid mode falls back to Survival via existing `game_mode_info`. Text fits
at 4:3: longest `"MODE: HARDCORE"` at scale 2 is ~168 px wide, left bound
16 → 184 < fuel-bar left 200; pause panel width 300 fits centered; game-over
value column fits inside panel. Mode changes after selection/restart/mode
change update automatically because rendering reads `es->mode` read-only.

**Rationale**: FR-090 / US4 require visible current mode during play and
identifiable on pause/game-over for all modes. Using `es->mode` instead of
`gc->flow.mode_index` stays correct after restart and avoids stale menu
highlight state.

**Alternatives considered**:
- *`gc->flow.mode_index`*: rejected; could differ from actual session mode.
- *Add mode field to `HudSnapshot`*: rejected; `HudSnapshot` is strictly
  existing API and mode comes from existing read-only metadata.

---

## D6. Carried-wood bundle mapping and readability

**Decision**: Refine `visual_bundle_sticks(carried_count, carry_limit)`:
- `0` when `carried_count == 0` or `carry_limit == 0`.
- Clamp `carried = min(carried_count, carry_limit)`.
- If `carry_limit <= 4`: return `min(carried, 4)` (exact stick count; for the
  default `carry_limit == 3`: 0→0, 1→1, 2→2, 3→3; `(99,3)→3`).
- If `carry_limit > 4`: return
  `1 + ((carried - 1) * 3) / (carry_limit - 1)` (1..4 proportional; e.g.,
  limit 8: 1→1, 4→2, 8→4).

Keep derivation read-only each frame (`gc->carried_count`, read-only
`carried_kinds` for tint), hidden entirely at 0. Improve hero bundle geometry
placement in `platform_models.c` so 1–4 sticks are visible from the normal
gameplay chase camera and close-up, remain clear of facing/lantern, form a
readable growing bundle, and draw pale cut-end accents. No cached stick
count; theft/stoke/pickup/restart/mode-change reflect immediately or reset
via `goldfish_ctx_init`.

**Rationale**: FR-091 says visible count matches carried count up to the
carry limit and hidden at zero. M8's formula displayed 4 sticks for 3 carried
in the default limit, contradicting exact count; the refined rule matches
exactly for normal limits while keeping a cap-4 readable bundle for larger
limits. Existing M8 test expectations change deliberately.

**Alternatives considered**:
- *One stick mesh per carried piece up to MAX_CARRIED (8)*: rejected;
  clutter/draw cost, and carry limit is 3 normally.
- *New inventory field*: forbidden; read-only derivation is required.

---

## D7. Balance and mode pacing tuning (FR-087)

**Decision**: Apply before/after tunables (shared defaults = Survival):

| Tunable | M8 Survival | M9 Survival | M8 Chill | M9 Chill | M8 Hardcore | M9 Hardcore |
|---------|------------:|------------:|---------:|---------:|------------:|------------:|
| `base_drain_per_sec` | 1.0 | **0.85** | 0.5 | **0.40** | 1.5 | **1.60** |
| `difficulty_factor` | 0.05 | **0.035** | 0.025 | **0.020** | 0.075 | **0.090** |
| `enemy_count` | 3 | **4** | 0 | **0** | 8 | **10** |
| `enemy_approach_rate_min` | 0.15 | **0.20** | 0.15 | **0.20** (inherited, unused) | 0.25 | **0.35** |
| `enemy_approach_rate_max` | 2.0 | **2.20** | 2.0 | **2.20** (inherited, unused) | 2.5 | **2.80** |
| `theft_protection_ticks` | — | **120** | — | **120** | — | **120** |
| `feedback_flash_ticks` | — | **30** | — | **30** | — | **30** |

Unchanged: fuel 100/0/100, stoke 15/30, pickup 2.5, stoke range 3.0, carry
limit 3, carry slow 0.10/prop, player speed 8, world 30, enemy spawn 20–28,
reach 1.5, harass factor 0.5×base per enemy, audio thresholds/intervals,
control tunables, prop scatter, sparks.

No-input static drain times (analytic, no enemies/harass):
- Survival: `0.85t + 0.0175t² = 100` → ~55.1 s.
- Chill: `0.40t + 0.010t² = 100` → ~82.0 s (enemy-free).
- Hardcore: `1.60t + 0.045t² = 100` → ~32.6 s.
60-tick idle fuel (exact discrete): Survival ~99.13, Chill ~99.59,
Hardcore ~98.36 (M6 test update from 99.0/99.5/98.5).

Justification: Survival stays near the ~55 s baseline but shifts pressure to
enemies (4 vs 3, slightly faster approach); Chill becomes materially more
relaxed (~82 s, no enemies); Hardcore becomes clearly harsher (~33 s, 10
enemies, faster approach). Host tests pin presets and scripted pacing
differences (no-input and scripted stoke/evade) and use deterministic seeded
runs. `test_egm_state.c` default pins (base_drain 1.0 → 0.85, plus new
tunables and sizes) and `test_m6_game_modes_flow.c` preset/60-tick fuel pins
update deliberately; untouched rules keep their tests unchanged.

**Rationale**: FR-087/SC-050 require documented, deterministic, measurably
distinct mode behavior without unintended rule changes. Keeping the same
drain/enemy formulas and changing only tunables preserves all mechanics and
makes evidence comparisons direct.

**Alternatives considered**:
- *New drain mechanics (e.g., regen, weather)*: out of scope and risks
  breaking M1–M8 acceptance.
- *Make Chill base 0.35*: ~88 s but raises stall risk; 0.40 gives clear
  separation while keeping gathering loop relevant.
- *Per-mode theft windows*: adds rule complexity; keep uniform 120 ticks.

---

## D8. Enemy catch and stick theft rule (FR-088)

**Decision**:
- **Catch detection**: during `enemy_update`, after an alive enemy's final
  position, if `(e->x - player_x)² + (e->z - player_z)² <= enemy_reach_radius²`
  (inclusive), it is a catch candidate. `EnemyTickResult` gains
  `player_catch` (1 if any) and `catch_slot` (lowest alive enemy slot in
  range; `0xFFFFFFFFu` when none). Catch detection is independent of fuel
  (unlike game-over `contact`, which remains fuel ≤ `fuel_min` at campfire).
  Destroyed slots (`alive == 0`, including light-destroyed this tick) never
  catch.
- **Theft state** (`GoldfishContext.feedback`, transient, zeroed by
  `goldfish_ctx_init`):
  - `theft_cooldown_ticks` — remaining protection window (`0` = armed);
  - `theft_flash_ticks` — remaining theft feedback display;
  - `pickup_flash_ticks`, `stoke_flash_ticks` — remaining interaction
    feedback display;
  - `total_stolen` — successful theft count this session (feedback/tests);
  - `last_theft_enemy` — slot of last thief (init `0xFFFFFFFFu`, valid when
    `total_stolen > 0`).
- **Theft rule** (`theft.c/.h`, called in `sim_tick` step 3g after enemy
  update, before audio update/telemetry/game-over):
  1. Decrement non-zero feedback timers by 1 at the start of the playing
     enemy step (timers only tick while PLAYING; pause/game-over freeze via
     the flow gate, restart resets via `goldfish_ctx_init`).
  2. Apply theft only when the tick is still playing (`!session_over` after
     contact latch), `er.player_catch != 0`, `theft_cooldown_ticks == 0`, and
     `gc->carried_count > 0`.
  3. On theft: pop one stick LIFO (`carried_count--`, `carried_kinds[count]=0`),
     set `theft_cooldown_ticks = cfg->theft_protection_ticks` (120),
     `theft_flash_ticks = cfg->feedback_flash_ticks` (30),
     `total_stolen++`, `last_theft_enemy = er.catch_slot`, emit
     `AUDIO_CUE_THEFT` intensity 1.0.
  4. Zero carried or cooldown active → no theft, no feedback, cooldown not
     armed/re-armed. Because only the selected single slot is processed and
     cooldown gates later ticks, overlapping enemies steal at most one stick
     per window; with 120-tick window the next catch can steal at tick
     `T + 120` or later.
- **Tick order (documented in sim.c/sim.h)**: flow gate → elephant tick →
  prop respawn → derived light → input ring → movement/aim → controls →
  spark update → interact (pickup/stoke) → light refresh → [timers;
  flashlight/enemy update; contact latch; if playing: theft; harass drain] →
  audio update → visible set → telemetry++ → game-over check. Same-tick
  interaction precedes enemy catch (a stick picked up same tick can be
  stolen same tick; a stoke reducing count first is seen by theft); pickup/
  stoke/fire-out audio events precede a same-tick THEFT event because
  interact emits before audio_update/theft.
- **Feedback**: audible `AUDIO_CUE_THEFT`; HUD shows `STOLEN!` for
  `theft_flash_ticks`, carried count updates immediately, hero bundle derived
  count shrinks next frame; optional deterministic HUD accent flash. No new
  enemy types/combat/health, no save changes.

**Rationale**: Reuses existing reach/harass geometry, keeps detection
testable in `enemy_update`, and puts transient protection/feedback state in
Goldfish where it belongs. 120 ticks = 2.0 s matches dash cooldown cadence and
gives recovery time without feeling unresponsive; 30 ticks = 0.5 s matches
short HUD feedback. Lowest-index slot selection is fully deterministic from
state. Pause/game-over/restart semantics fall out of the flow gate and init.

**Alternatives considered**:
- *Store cooldown in ElephantState*: rejected; session transient per-frame
  interaction state belongs in Goldfish and must reset on session start.
- *Separate per-enemy cooldown array*: rejected; unnecessary since at most
  one theft per window globally and statement says "at most one stick per
  catch/protection window".
- *Steal on contact even at zero sticks → negative/error*: rejected; zero
  stays zero.
- *Pool of random enemy*: rejected; determinism and simplicity favor lowest
  alive slot in reach.
- *Cooldown in seconds/wall clock*: rejected; tick-based only.

---

## D9. Theft audio cue

**Decision**: Append `AUDIO_CUE_THEFT` after `AUDIO_CUE_FIRE_OUT` before
`AUDIO_CUE_COUNT` (count 4 → 5). Add a seventh static voice in
`platform_audio.c` mapped to a new baked `g_pcm_theft` array. Produce
`assets/audio/theft.wav` offline as a distinct short CC0-derived cue (trimmed/
edited from the existing CC0 `enemy_hiss.wav` or a new CC0 recording),
normalized/processed with the existing chain, documented in
`assets/audio/CREDITS.md`; regenerate `platform_audio_pcm.h` with `make pcm`
(deterministic/checked in). Tests cover cue value/count, emission exactly on
successful theft, ordering vs pickup/stoke/fire-out, and platform mapping
compiles. If waveform reuse is chosen at implementation, the plan requires
distinct audible identity from the continuous proximity hiss.

**Rationale**: FR-088 requires audible theft feedback; existing cue enum
values must stay stable (append only) so prior tests/platform mapping keep
meaning. Reusing `make pcm`/wav2c keeps no runtime synthesis/heap and early
read-only `.rodata` arrays (avoiding the known M4 runtime-PCM-store GX issue).

**Alternatives considered**:
- *Reuse `AUDIO_CUE_ENEMY_HISS` only*: rejected; theft would be
  indistinguishable from proximity hiss.
- *Synthesize at runtime*: rejected; prior Dolphin GX regression and no-heap
  read-only asset pattern.
- *Insert cue before existing values*: rejected; would renumber M4 cues/tests.

---

## D10. Pickable-vs-decoration cue, interaction target and prompts

**Decision**:
- **Core target helper** (`wood_gathering.h/.c`):
  ```c
  typedef enum WoodInteractAction {
      WOOD_ACTION_NONE = 0,
      WOOD_ACTION_PICKUP,
      WOOD_ACTION_STOKE
  } WoodInteractAction;
  #define WOOD_NO_PROP_INDEX 0xFFFFFFFFu
  typedef struct WoodInteractTarget {
      u32 action;
      u32 prop_index;
      f32 x, z;
      const char *prompt;
  } WoodInteractTarget;
  void wood_interact_target(const ElephantState *es,
                            const GoldfishContext *gc,
                            f32 player_x, f32 player_z,
                            WoodInteractTarget *out);
  ```
  Rules mirror `wood_handle_interact`/`wood_pickup`/`wood_stoke` exactly:
  1. If `carried_count > 0` and `wood_near_campfire(es, px, pz)` → STOKE at
     `(0,0)`, prompt `"A: STOKE"`.
  2. Else nearest active prop within inclusive `pickup_range`, lowest index
     wins ties (same loop as `wood_pickup`):
     - if `carried_count < min(carry_limit, MAX_CARRIED)` → PICKUP with
       `prop_index`/position, prompt `"A: PICK UP"`;
     - if at cap → action NONE but still `prop_index`/position + prompt
       `"CARRY FULL"` (target highlighted, action unavailable).
  3. Else NONE, `prop_index = WOOD_NO_PROP_INDEX`, `x=z=0`, prompt `NULL`.
  Always zero-fills `out` first; never mutates state.
- **Pickup/stoke feedback**: on successful `wood_pickup` set
  `gc->feedback.pickup_flash_ticks = es->balance.feedback_flash_ticks`; on
  successful `wood_stoke` (stick consumed, even if clamped at max) set
  `stoke_flash_ticks`. Existing audio cues + sparks + immediate count remain.
- **Pickable visual cue (platform)**: active `StaticProp` pickups get a
  consistent readable cue distinct from decor: pale cut-end tint using
  `VISUAL_ROLE_PICKUP_CUE`, bright branch/log faceting, and a small
  deterministic warm ember glint billboard above the prop (pulsing via
  `anim_tick`, additive pass) always visible when active. Decorative fallen
  logs/bark/grass/rocks/lanterns use dark bark/stone/green roles, no pale
  cut-end/glow cue. In range, the selected target gets a larger pulsing
  highlight ring/glow (or campfire warm ring pulse for STOKE) computed
  read-only via `wood_interact_target`; prompt drawn centered at
  `PLATFORM_PROMPT_Y` (`A: PICK UP` / `A: STOKE` / `CARRY FULL`), clear of
  compass/carried HUD and scene action.
- **Immediate HUD feedback**: pickup/stoke set flash timers; HUD shows
  `+1 WOOD` on pickup flash, `STOKED` on stoke flash (and `STOLEN!` on theft
  flash) near carried readout/feedback slot, with carried text updated the
  same frame from `hud_snapshot_build_gc`. Strings documented in platform
  contract; timers decrement deterministically and freeze paused/game-over.
- `platform_models_props` signature extends to `(ctx, es, gc)` (read-only) so
  target/highlight and cue derive from current state; unchanged behavior on
  fallback (flat props drawn without textured cue if fallback; prompt is text
  path only, fallback stays playable via bars/primitive HUD).

**Rationale**: Single pure helper guarantees highlight/prompt match the real
interact action and is host-testable. Visual cue is consistent, deterministic
and cheap (one billboard per active prop max 32 + one highlight). No new
interaction mechanics/ranges.

**Alternatives considered**:
- *Platform-only target selection*: rejected; risks divergence from pickup
  tie-breaking/ranges and hard to host-test.
- *Make pickups glow orange like flames*: rejected; confuses fire/hazard
  reading and could compete with campfire anchor; pale cut-end + small glint
  stays distinct.
- *Prompt only, no world highlight*: rejected by FR-089.
- *Add extra prop types/decoration changes*: out of scope.

---

## D11. Capture strategy for M9 evidence

**Decision**:
- Before set: accepted M8 captures under
  `specs/008-reference-art-upgrade/captures/` are the baseline (no recapture).
- After set under `specs/009-mood-ui-gameplay-polish/captures/`:
  campfire close-up, gameplay near/far from fire at normal and low fuel,
  mode select (all three highlighted cards), HUD/pause/game-over for all
  three modes, fallback menu/gameplay/pause/game-over, pickup/carry at
  0/1/limit, stoke feedback, theft feedback, plus showcase hero/enemy/campfire
  framing as needed for gap review.
- Diagnostic capture builds only (shipping input/build unaffected):
  - existing `make capture` — standard timeline (still deterministic; frame
    mapping re-verified because survival drain timing/tuning changed);
  - existing `make capture-showcase` — M8 showcase windows retained (new
    framing window appended after tick 600 if needed);
  - new `make capture-m9` (`-DNF_CAPTURE -DNF_CAPTURE_M9`) — extended pure
    tick→input script (mode cycling, movement path to props, pickup to 1 and
    carry limit, stoke, catch/theft, pause/restart/change-mode); exact tick
    windows pinned as constants and recorded in evidence once verified in
    Dolphin;
  - new `make capture-fallback` (`-DNF_CAPTURE -DNF_FORCE_FALLBACK`) —
    diagnostic compile macro forces texture/font init failure so the
    existing primitive fallback is captured deterministically (compiled out
    of shipping).
- Frame-dump empirical mapping recorded; two cold-boot identical runs over
  overlapping frames; pause/game-over frozen windows verified; 60s
  max-entity OSD performance on Hardcore (10 enemies, all decor, active
  effects); fallback playability verified; provenance checked via grep/diff
  and credits.

**Rationale**: M8 proved deterministic capture and showcase builds. Extending
diagnostic builds keeps shipping clean while making every required M9
evidence state reproducible. `NF_CAPTURE_M9` keeps tick-scheduled inputs
pure; scripts must not mutate EGM directly.

**Alternatives considered**:
- *Alter shipping input*: forbidden.
- *Inject EGM state for screenshots*: rejected; captures should prove real
  flow/actions.
- *Manual-only action captures*: rejected for determinism/evidence.

---

## D12. Testing, boundary and performance approach

**Decision**:
- New `tests/test_m9_polish.c` (`nf_suite_m9_polish_run()`), registered last
  in `tests/test_main.c`, covering: layout pins (220/6016/16/24/36/144/
  MAX_DECOR/TARGET/KIND_COUNT), new palette roles/order, decor layers &
  invariants (ridge outside bounds, mid band, fern inner rule, determinism),
  `visual_bundle_sticks` exact/proportional/edges, balance presets &
  scripted pacing (60-tick idle values, time-to-zero ordering/no-input,
  stoke/evade sanity, Chill enemy-free, Hardcore harsher), `wood_interact_target`
  rules/tie-breaking/cap/stoke precedence/prompts, pickup/stoke flash timers,
  `FeedbackState` init/reset/freeze semantics, `theft` scenarios (N>1→N-1,
  N=0 stays 0, cap/no negative, overlapping enemies one per window, cooldown
  boundary 120 ticks, deterministic lowest slot, LIFO kind removed, same-tick
  pickup/theft order, pause/game-over freeze, restart reset, THEFT audio
  event/order, `EnemyTickResult` catch selection incl. destroyed slots),
  `audio_events` cue count.
- Update deliberate existing pins: `test_egm_state.c` (sizes, defaults),
  `test_m4_shadows_audio.c` (`sizeof(EnemyTickResult)`/fields if asserted,
  default values only where derived), `test_m6_game_modes_flow.c` (presets,
  60-tick fuel), `test_m7_visual_identity.c` (palette count/new entries),
  `test_m8_reference_art.c` (decor pins/bundle mapping), and any test helper
  constructing `GoldfishContext`/`BalanceConfig` unchanged otherwise.
- Boundary guards stay 3/3: no hardware headers in core, no heap in
  core/platform, no wall-clock/rand in core. Presentation remains free of
  `CoreRng`.
- Performance: keep fixed counts; if frame pressure appears, degrade
  presentation only in order: decor target 180→148→120 (keep ring), smoke
  12→8, embers 32→24, ridge count 24→16, glow layers; never drop gameplay
  enemies/pickups/HUD. Re-run determinism/readability after degradation.

**Rationale**: Host tests prove all deterministic gameplay/UI data rules
without devkitPro; deliberate pin updates are localized and documented;
performance degradation order bounds risk on real Wii.

**Alternatives considered**:
- *Separate suite per subsystem*: unnecessary; one M9 suite consistent with
  M8 pattern.
- *Skip updating existing pins by hardcoding old configs*: would hide
  tuning; explicit deliberate updates are clearer.
