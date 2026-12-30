# Implementation Plan: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Branch**: `009-mood-ui-gameplay-polish` | **Date**: 2026-12-28 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `/specs/009-mood-ui-gameplay-polish/spec.md`

## Summary

M9 closes the remaining gap between the accepted M8 scene and the six mood
references while polishing the interface and tightening the survival loop. It
is delivered in three ordered, independently acceptable stages:

1. **Stage 1 — Visual mood and layered forest composition (US1, P1).**
   Begin with a documented side-by-side review of the M8 captures against the
   six inspiration references. Deepen the scene with a layered forest
   composition (near/mid pine layers with lane windows, distant ridge
   backdrop, richer understory), stronger warm orange/amber firelight against
   deeper cool blue-black night, richer embers/smoke/glow, and more varied
   menu/gameplay/showcase framing. All decorative additions remain
   presentation-only, deterministic, fixed-count, and off gameplay state.
2. **Stage 2 — Cohesive ember-lit UI, mode indicator and carried-wood view
   (US2 + UI/view part of US4, P1/P2).** Restyle mode select, HUD, pause,
   game-over and overlays into one ember-lit pixel-interface language with
   clearer hierarchy, selection/focus cues, control hints, active mode text
   on HUD/pause/game-over, and a clearer hero carried bundle whose visible
   stick count matches carried wood up to the carry limit (exact 0/1/2/3 for
   the default limit of 3) and hides completely at zero.
3. **Stage 3 — Gameplay balance, enemy stick theft, interaction clarity and
   feedback (US3 + gameplay part of US4, P2).** Retune fuel drain, enemy
   pressure and mode presets with documented before/after values; add a
   deterministic enemy catch that steals exactly one carried stick per
   protection window (with reset/freeze rules); add pickable-vs-decoration
   cues, range target highlight and pickup/stoke/stolen prompts and feedback;
   then run the full capture, determinism, performance, fallback and
   provenance validation.

The work keeps the M7/M8 constraints: hardware-free deterministic core,
read-only presentation over EGM state, no heap in core/platform, no runtime
asset loading, and fixed-count procedural GX geometry. The only EGM shape
changes are deliberate, documented and host-pinned: two `BalanceConfig`
tunables (212 → 220 bytes), one transient `FeedbackState` block in
`GoldfishContext` (5992 → 6016 bytes), and two result fields on
`EnemyTickResult` (12 → 16 bytes). No persistent save format changes.

## Technical Context

**Language/Version**: C11 for core and platform (devkitPPC
`powerpc-eabi-gcc` for Wii; native macOS `clang` for host tests). Existing
C++17 flags unchanged; no new C++ source.

**Primary Dependencies**: Existing `libogc`, `GRRLIB` 3D/GX path, `libfat`,
`aesndlib`, offline host bakers (`tools/bake_textures.c`,
`tools/wav2c.c`). No new libraries, loaders, or downloaded assets.

**Storage**: No save-format change (`save_codec` v1/v2 layout untouched).
Session/transient state only: `BalanceConfig` +2 `u32` tunables (220 bytes);
`GoldfishContext` appends a 24-byte transient `FeedbackState` (6016 bytes);
`EnemyTickResult` grows to 16 bytes. New/changed decor lives in
`static const`/platform presentation storage (`DecorInstance[192]` in
`.bss`, 3,840 bytes); textures remain baked into
`platform_textures_data.h` (`static const`).

**Testing**: Host unit tests with native clang
(`env -u DEVKITPPC -u DEVKITPRO make test`), boundary guards
(`make check-boundary`), Wii `.dol` builds (`make all`, `make capture`,
`make capture-showcase`, new diagnostic M9 capture and fallback builds),
deterministic Dolphin captures and manual hardware review. Existing 182 host
tests stay green except deliberate updates to pins/tunables documented in
data-model; new `tests/test_m9_polish.c` adds theft/balance/prompt/decor/UI
helpers tests.

**Target Platform**: Nintendo Wii via `libogc` + `GRRLIB`/GX fixed-function
pipeline, 640×480 4:3 reference display, fixed 60 Hz simulation/render target.
Host validation on macOS.

**Project Type**: Single project — C11 game core (`src/core/`) + Wii platform
layer (`src/platform/`) + host tests (`tests/`) + host tools (`tools/`).

**Performance Goals**: Maintain 60 Hz / ~60 updates per second over a 60-second
maximum-entity session (Hardcore max 10 enemies, 32 props, sparks, 180 decor
instances incl. ridge/understory, smoke/ember/glow passes) with no sustained
frame drops; keep geometry fixed-count and bounded, no heap, no dynamic
vertex buffers.

**Constraints**:
- `src/core/*` remains 100% hardware-free and deterministic (no heap, no wall
  clock, no `CoreRng` in presentation, no EGM writes from presentation).
- `src/platform/*` remains free of heap calls, reads EGM through `const`
  pointers only, stores only transient presentation state.
- Fixed 60 Hz tick order remains deterministic; M9 adds theft to the enemy
  step and documents exact same-tick pickup/stoke/theft ordering.
- Two hardware lights stay unchanged (`GX_LIGHT0` campfire, `GX_LIGHT1`
  player lantern); lantern remains strictly subordinate to a lit campfire and
  off on menu.
- Existing 4:3 geometry, screen flow, menu labels, item counts, controls,
  pixel-font identity and fallback path preserved; no new modes/screens/save
  fields/mechanics beyond M9 scope.
- All visual/audio assets are original or CC0-compatible with credits updated;
  inspiration images remain aesthetic-only and never loaded/shipped/copied.
- M8 Stage 1 acceptance prior to Stage 2 remains recorded and unchallenged;
  real-Wii sign-off may remain **pending**.

**Scale/Scope**: 1 renderer/scene, 3 stages; core additions: `theft.*`, wood
target helper, balance tunables/mode presets, transient feedback fields,
`visual_bundle_sticks` mapping refinement, decor layer extension, palette
roles; platform additions: UI skin + mode/prompt/feedback drawing, layered
decor/ridge/understory models, atmosphere tuning, pickable cue/highlight,
theft cue PCM/layer, diagnostic capture timelines. About 1 new core module,
1 new/updated test suite, 4 palette roles, 2 decor kinds, 1 new audio cue.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Gate | Evidence in plan | Status |
|-----------|------|------------------|--------|
| I. Elephant-Goldfish Separation | New state classified before writing; persistent vs transient separation preserved | `BalanceConfig` gains two session tunables; theft timers/feedback are transient `GoldfishContext.feedback` reset by `goldfish_ctx_init`; no `ElephantState` or save-format change (data-model §2/§5) | PASS |
| II. Host-Testable Core Boundary | `src/core/*` stays hardware-free C11 and host-testable | All new gameplay/visual rules (theft, prompts, balance profiles, bundle mapping, decor layers, palette) are pure core C11 with native clang tests; no hardware headers | PASS |
| III. Deterministic 60 Hz Simulation | Fixed tick order, no wall clock/CoreRng drift, deterministic presentation | Theft selection uses lowest alive slot and fixed timers; tick order documented; UI/decor/atmosphere derive from `anim_tick` + read-only EGM; no `CoreRng` in presentation | PASS |
| IV. Hardware I/O Isolation | GX/audio/input only in `src/platform/*` behind narrow interfaces | Core exposes pure helpers/state; platform consumes read-only and owns GX/UI/audio/capture paths; no heap | PASS |
| V. Milestone-Scoped Delivery | Independently testable stages, prior milestones preserved, evidence + pending-real-Wii honesty | Three ordered stage gates with host/boundary/build/capture checks; M1–M8 regression tests; before/after evidence; real-Wii marked pass/pending | PASS |

**Post-Design Re-Check (after Phase 1 artifacts)**: PASS. No constitution
violations; no Complexity Tracking entries required. The M8 fixed-count
procedural GX clarification remains in force (no dynamic buffers/loaders/heap);
M9 adds no new guardrail exceptions.

## Project Structure

### Documentation (this feature)

```text
specs/009-mood-ui-gameplay-polish/
├── plan.md              # This file (/speckit.plan command output)
├── research.md          # Phase 0 output — decisions, tuning, alternatives
├── data-model.md        # Phase 1 output — pins, state, balance, UI/data tables
├── quickstart.md        # Phase 1 output — staged validation & capture matrix
├── contracts/           # Phase 1 output — interface and asset contracts
│   ├── core-api.md
│   ├── platform-interface.md
│   └── visual-assets.md
├── checklists/
│   └── requirements.md  # Created by /speckit.specify
├── gap-review.md        # Stage 1 deliverable: side-by-side gap review + status
├── evidence.md          # Final validation/capture/balance evidence
└── tasks.md             # Phase 2 output (/speckit.tasks — not created here)
```

### Source Code (repository root)

```text
src/
├── core/                         # hardware-free deterministic core
│   ├── balance_config.h          # EXTEND comment/doc; fields stay with struct
│   ├── elephant_state.c          # UPDATE: M9 default/mode tunables + feedback tunables
│   ├── game_mode.c/.h            # UPDATE: tuned Chill/Hardcore presets (metadata strings unchanged)
│   ├── enemy.h/.c                # EXTEND: EnemyTickResult player_catch/catch_slot; lowest-index rule
│   ├── theft.c/.h                # NEW: catch theft, protection window, timers, feedback
│   ├── wood_gathering.c/.h       # EXTEND: wood_interact_target(), pickup/stoke flash timers
│   ├── goldfish_ctx.h            # EXTEND: FeedbackState feedback (transient; 6016 bytes)
│   ├── sim.c                     # UPDATE: call theft/feedback timers in enemy step; order doc
│   ├── audio_events.h            # EXTEND: AUDIO_CUE_THEFT
│   ├── audio.c                   # (unchanged unless needed; theft event emitted in theft.c)
│   ├── visual_theme.c/.h         # EXTEND: 4 new roles (36 total / 144 bytes)
│   ├── visual_motion.c/.h        # UPDATE: visual_bundle_sticks exact count for limits <=4
│   ├── decor_layout.c/.h         # EXTEND: 192 cap/180 target, mid pine layer, ridge, fern
│   └── hud_format.* / game_flow.* / save_codec.* / controls.* / ... unchanged
├── platform/
│   ├── platform_models.c/.h      # EXTEND: ridge/fern, pickable cue, props(ctx,es,gc), bundle polish
│   ├── platform_render.c/.h      # EXTEND: UI skin, mode/prompt/feedback, atmosphere/framing
│   ├── platform_ui.c/.h          # EXTEND: ember panel/border helpers as needed (same 2D format)
│   ├── platform_audio.c          # EXTEND: theft voice + cue mapping
│   ├── platform_audio_pcm.h      # REGENERATE via make pcm (new theft cue source)
│   ├── platform_capture.c        # EXTEND diagnostic script(s) for M9 captures (shipping unaffected)
│   ├── platform_textures.*       # unchanged catalog unless new UI texture is added (see contract)
│   └── main.c                    # minimal diagnostic/build hook if needed
└── ...
tests/
├── test_egm_state.c              # UPDATE: layout pins 220/6016, default tunables
├── test_m4_shadows_audio.c       # UPDATE: EnemyTickResult size/fields, default-derived values if touched
├── test_m6_game_modes_flow.c     # UPDATE: tuned preset/60-tick fuel expectations (deliberate)
├── test_m7_visual_identity.c     # UPDATE: palette count/values (36 roles)
├── test_m8_reference_art.c       # UPDATE: decor pins + bundle exact-count mapping
├── test_m9_polish.c              # NEW: theft, prompts, balance profiles, decor layers, UIX rules
├── test_main.c                   # REGISTER: nf_suite_m9_polish_run()
└── ... (all other suites unchanged)
tools/
└── wav2c.c / bake_textures.c     # unchanged; assets/audio/theft.wav consumes existing baker
assets/
├── audio/theft.wav + CREDITS.md  # UPDATE provenance for new CC0/derived cue
├── visual/CREDITS.md             # UPDATE M9 palette/geometry/UI provenance note
docs/
└── art-direction.md              # UPDATE M9 layered composition/UI notes
Makefile                          # EXTEND: capture-m9 / capture-fallback targets; help text
```

**Structure Decision**: Single-project repository. Pure deterministic rules
(theft/catch, protection timers, prompt target selection, mode balance,
bundle mapping, decor layers, palette) live in `src/core/` so they compile
with native clang and are host-tested without devkitPro. All hardware I/O
(GX geometry, UI drawing, audio voices, capture scripting) stays in
`src/platform/`. `sim.c` remains the single owner of tick ordering. The
existing offline bakers remain the only asset generation path; no runtime
loaders or heap.

## Implementation Strategy (Ordered Stages)

### Stage 1 — Visual Mood and Layered Forest Composition (US1, P1)

1. **Gap review first (FR-079)**: compare the M8 accepted captures
   (`specs/008-reference-art-upgrade/captures/s2_*`) against the six
   `assets/inspirations/*.jpeg` references; record prioritized gaps in
   `gap-review.md` across silhouette density, fire contrast, composition/
   framing, depth/environment detail, and UI integration. Mark each gap
   target-resolved or deferred; references stay unloaded aesthetic-only.
2. **Core visual/decor rules**: append `VISUAL_ROLE_FOREST_RIDGE`,
   `VISUAL_ROLE_UNDERSTORY`, `VISUAL_ROLE_PICKUP_CUE`,
   `VISUAL_ROLE_UI_PANEL_EDGE` (36 roles / 144 bytes); extend
   `decor_layout` to 192 capacity / 180 target with 48 outer ring pines,
   36 mid layer pines (0.42–0.68 half with lane gaps), 24 distant ridge
   silhouettes (0.98–1.35 half), 72 mixed scatter incl. new `DECOR_FERN`;
   keep inner clear 6.0, prop clearance 2.5, min spacing 1.6 for playable
   decor; ridge only outside playable bounds; update pins/tests.
3. **Platform scene/layer rendering**: draw ridge silhouettes (large dark
   blue-black layered conifers/ridge, fog-faded), ferns, richer mid pine
   scale/height variation; extend visual ground/backdrop subtly beyond the
   playable 30 half-size so ridge bases do not float; keep playable center
   and lanes open, no camera clipping.
4. **Atmosphere and framing**: retune platform-only light/fog/ambient
   constants for deeper cool night falloff and richer warm fire diffuse;
   enrich flame/ember/smoke/glow counts and scale within bounded counts;
   keep campfire the brightest anchor across normal/low fuel, lantern
   clamp/lantern-off-on-menu intact; vary menu orbit, gameplay chase camera,
   and showcase windows/framing constants intentionally. No EGM writes, no
   light count change, no gameplay drift.
5. **Stage 1 validation**: host tests + boundary + `make all`/`make capture`
   /`make capture-showcase`; deterministic before/after capture set and
   side-by-side gap review updated; accept Stage 1 before Stage 2.

### Stage 2 — Cohesive UI Polish, Mode Indicator and Carried-Wood View (US2 + view US4)

6. **UI skin**: unify ember-lit panel/card/row/border treatment across mode
   select, HUD, pause, game-over, overlays, and fallback safety; establish
   hierarchy (titles, values, captions, hints), accent/selected/focus cues,
   consistent spacing/alignment within 4:3, deterministic styling derived from
   `anim_tick` where animated (frozen on pause/game-over); preserve all
   existing strings/item counts/controls/flow and the existing primitive
   fallback path.
7. **Current-mode indicator**: render `MODE: <game_mode_info(es->mode)->name>`
   on the gameplay HUD, pause overlay, and game-over (existing MODE row),
   readable and clipped-fit at 4:3 for all three modes; validate mode updates
   across selection/restart/mode change.
8. **Friendlier interface**: add clear focus/selection cues, action/control
   hints on mode select/pause/game-over (without changing controls or
   labels), and readable status hierarchy; verify max-length strings fit.
9. **Carried-wood bundle polish**: refine `visual_bundle_sticks()` so default
   `carry_limit=3` shows exactly 0/1/2/3 sticks (and limits ≤4 match count
   exactly; larger limits map 1..4), fully hidden at 0; improve bundle
   placement/readability from gameplay camera and close-up, keep derived
   read-only each frame and update across pickup/stoke/restart/mode change;
   strengthen immediate pickup/stoke HUD count feedback hooks prepared for
   Stage 3 timers.
10. **Stage 2 validation**: host tests/boundary/builds; UI captures at 4:3 for
    menu/HUD/pause/game-over/fallback; carried bundle 0/1/limit captures;
    repeated-frame determinism; accept Stage 2 before Stage 3.

### Stage 3 — Balance, Enemy Stick Theft, Interaction Clarity and Feedback (US3 + gameplay US4)

11. **Balance + mode pacing (FR-087)**: apply documented before/after values
    in `balance_config_default()` / `game_mode.c` (Survival baseline
    0.85/s, difficulty 0.035, 4 enemies; Chill 0.40/s, 0.020, 0 enemies;
    Hardcore 1.60/s, 0.090, 10 enemies, approach 0.35–2.80; Survival
    approach 0.20–2.20), add `theft_protection_ticks=120u`,
    `feedback_flash_ticks=30u`; update deliberate test pins and add scripted
    pacing tests distinguishing all modes.
12. **Enemy catch/theft (FR-088)**: extend `EnemyTickResult` with
    `player_catch` and lowest alive `catch_slot` within `enemy_reach_radius`
    of the player; add `theft.c/.h` transient `FeedbackState`, protection
    window (120 ticks), zero-carry no-op, exactly-one-stick LIFO steal,
    deterministic selection, pause/game-over freeze, restart reset,
    `AUDIO_CUE_THEFT` emission; wire into `sim_tick` enemy step before
    `audio_update` with documented same-tick order; add theft PCM voice/cue
    source + credits.
13. **Interaction clarity + feedback (FR-089)**: add pure
    `wood_interact_target()` (STOKE > nearest prop pickup > carry-full target
    with prompt; exact target/pickup/stoke rules for renderer); set
    pickup/stoke feedback timers on success; render always-visible pickable
    vs decor cue, in-range target highlight, `A: PICK UP` / `A: STOKE` /
    `CARRY FULL` prompt, and immediate HUD pickup/stoke/stolen feedback;
    highlight campfire/target prop as appropriate; keep prompt/highlight
    clear of enemies/HUD.
14. **Diagnostic captures/evidence**: extend diagnostic capture timeline(s)
    for pickups/carry 0/1/limit, stoke, theft, all-mode HUD/pause/game-over,
    near/far fire normal/low fuel; forced-fallback diagnostic build; keep
    shipping input untouched. Run full host/boundary/build/determinism/
    performance/fallback/provenance validation and record before/after
    evidence, gap-resolution summary, balance/mode-pacing diff, provenance
    and real-Wii status (pass or **pending**).

## Phase 0 / Phase 1 Outputs

- **Phase 0**: `research.md` — decisions and alternatives for gap review,
  layered composition, atmosphere, UI skin, mode/mode-label, carried bundle,
  balance values/pacing checks, theft rule/window/order, audio cue, pickable
  cue/prompt, capture strategy, performance/determinism/fallback.
- **Phase 1**: `data-model.md`, `contracts/core-api.md`,
  `contracts/platform-interface.md`, `contracts/visual-assets.md`,
  `quickstart.md`.

## Complexity Tracking

No constitution violations or unjustified complexity. No entries required.
