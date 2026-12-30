# M9 Gap Review — Accepted M8 Captures vs. Inspiration References

- **Date:** 2026-12-29
- **Baseline (before):** accepted M8 captures under
  `specs/008-reference-art-upgrade/captures/` (`s2_*` gameplay, campfire,
  mode-select, pause, game-over, fallback, performance, and `s1_*` actor
  views), reused unmodified.
- **References:** all six files under `assets/inspirations/` —
  `enviroment.jpeg`, `campfire.jpeg`, `hero in enviroment.jpeg`,
  `enemies in enviroment.jpeg`, `hero.jpeg`, `enemy.jpeg`.
- **Provenance rule:** the inspiration JPEGs are **aesthetic reference only**:
  never loaded by the game or build, never shipped, and never copied into
  `src/`, `assets/visual/`, generated headers, captures, or build outputs. No
  pixels, geometry, or audio are derived from them. All M9 changes are original
  deterministic fixed-count procedural GX work.
- **Status values:** `open` (not yet addressed), `resolved` (with capture
  reference), `deferred` (with rationale). Statuses are updated as each stage
  is captured and accepted.

## Evidence reviewed

| Evidence | What it shows |
|----------|---------------|
| `specs/008-reference-art-upgrade/captures/s2_gameplay_chase_frame060.png`, `_frame300.png`, `_frame450.png` | Gameplay chase view: dark 60×60 clearing, single sparse outer pine silhouette ring, isolated logs/rocks/mushrooms, campfire small in center with narrow orange pool. |
| `specs/008-reference-art-upgrade/captures/s2_low_fuel_frame2550.png`, `_frame2750.png` | Low-fuel gameplay: nearly black clearing, campfire reduced to a small dim patch, sparse silhouettes, no visible layered depth. |
| `specs/008-reference-art-upgrade/captures/s2_campfire_orbit0..3_frame550..590.png` | Campfire close-up: blocky stone ring/logs/flame with a few embers and a thin smoke plume; background fades to flat black. |
| `specs/008-reference-art-upgrade/captures/s2_mode_select_frame020.png` | Mode select: plain dark rectangular panel over menu scene; flat 1 px border, minimal accent, no mode line/bundle context. |
| `specs/008-reference-art-upgrade/captures/s2_pause_frame620.png`, `s2_game_over_frame2874.png` | Pause/game-over: plain dim panel with list rows; functional but visually disconnected from an ember-lit skin. |
| `specs/008-reference-art-upgrade/captures/s2_fallback_menu_frame020.png`, `_gameplay_frame060.png`, `_pause_frame480.png`, `_gameover_frame2235.png` | Fallback primitive path: legible and playable; must remain unchanged in character. |
| `assets/inspirations/enviroment.jpeg` | Isometric campfire diorama: dense multi-depth layered pine walls, warm fire pool on a faceted ground slab, ground cover/grass/rocks/logs integrated, deep blue night backdrop with faint embers. |
| `assets/inspirations/campfire.jpeg` | Campfire hero close-up: large layered faceted flame, stone ring, radial log spokes, scattered embers and smoke, strong warm/cool bounce. |
| `assets/inspirations/hero in enviroment.jpeg` | Eye-level campfire scene: dense dark pine forest behind (ridge-like depth), warm firelit ground vs. deep cool shadows, hero lantern subordinated to campfire, ferns/rocks/logs dressing. |
| `assets/inspirations/enemies in enviroment.jpeg` | Forest corridor between trunks: layered depth, cool blue mist, warm distant campfire, dark rock-golem silhouettes with ember eyes, ferns and ground clutter. |
| `assets/inspirations/hero.jpeg` | Hero reference: carried wood bundle at hip (0–4 logs, pale cut ends), lantern, layered parka/pack/bedroll palette. |
| `assets/inspirations/enemy.jpeg` | Rock-golem reference: stacked stone masses, ember eyes; M8 already matches the form language. |

## Prioritized gaps

Priority: **P1** blocks the core mood read and is targeted by Stage 1;
**P2** improves cohesion/readability and is targeted by Stage 1 or Stage 2;
**P3** is opportunistic polish or deliberately deferred.

### 1. Silhouette density

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| SD-1 | P1 | Only one sparse outer pine ring surrounds the clearing (`s2_gameplay_chase_frame450.png`); references have dense, overlapping pine walls at multiple depths (`enviroment.jpeg`, `hero in enviroment.jpeg`, `enemies in enviroment.jpeg`). | Add a deterministic 36-pine mid wall at `0.42..0.68 * half` with cardinal lane windows kept open, plus 24 `DECOR_RIDGE` conifer silhouettes at `0.98..1.35 * half`; outer 48-pine ring preserved. | Stage 1 (T010–T012) | resolved (`m9_s1_gameplay_far_normal_frame300.png`, `m9_s1_gameplay_near_normal_frame060.png`) |
| SD-2 | P1 | Understory is thin: isolated grass/mushroom/rock props read as scattered specks, no fern clumps (`s2_gameplay_chase_frame060.png`, `s2_low_fuel_frame2550.png`). | Add `DECOR_FERN` understory clumps (inner-band allowed) and raise scatter budget to 72 at target 180, keeping lane/bounds/keep-out rules. | Stage 1 (T010–T012) | resolved (`m9_s1_campfire_closeup_frame560.png`, `m9_s1_gameplay_far_normal_frame300.png`) |
| SD-3 | P2 | Midground between outer ring and clearing shows large flat empty ground bands in gameplay chase. | Mid pines + ferns + denser scatter visually bridge the clearing edge to the outer ring; verify with Stage 1 gameplay captures. | Stage 1 (T010–T014) | resolved (`m9_s1_gameplay_near_normal_frame450.png`, `m9_s1_gameplay_far_normal_frame300.png`) |

### 2. Fire contrast

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| FC-1 | P1 | Night/fog is murky dark teal-black while the fire pool is small and low-intensity; contrast between warm fire and cool night is weak (`s2_gameplay_chase_frame450.png`, `s2_campfire_orbit1_frame560.png`). | Deepen cool ambient/fog/clear and strengthen warm orange/amber campfire diffuse/gain (`~0xFFB066FF`, gain within `0.86–0.90`) while keeping fire the brightest anchor at normal and low fuel. | Stage 1 (T013–T014) | resolved (`m9_s1_gameplay_near_normal_frame450.png`, `m9_s1_campfire_closeup_frame560.png`) |
| FC-2 | P1 | Campfire has only 24 embers and 10 smoke puffs; flame reads as a small flat stack compared with the layered faceted flame, ember field, and smoke in `campfire.jpeg` and `enviroment.jpeg`. | Increase fixed deterministic embers `24→32` and smoke `10→12`, retain stones/logs/flame layers/halo, scale coherently by read-only `campfire_light.intensity`. | Stage 1 (T011) | resolved (`m9_s1_campfire_closeup_frame560.png`) |
| FC-3 | P2 | Low-fuel frames (`s2_low_fuel_frame2550.png`) are almost unreadable: fire barely reads and the clearing goes black. | Re-check at low fuel after stronger warm gain / deeper ambient tuning: campfire must stay the brightest anchor and silhouettes remain legible without changing the fuel curve. | Stage 1 (T013–T014) | resolved (`m9_s1_gameplay_near_lowfuel_frame2400.png`, `m9_s1_gameplay_far_lowfuel_frame2465.png`) |
| FC-4 | P2 | Lantern glow is hard to separate from fire pool in chase frames; references keep lantern subordinate. | Hold `GX_LIGHT1` radius `6.5` / fraction `0.55` / min `0.94`, strictly below campfire and off on menu; verify in Stage 1 captures. | Stage 1 (T013–T014) | resolved (`m9_s1_gameplay_near_normal_frame450.png`; menu `m9_s1_mode_select_frame020.png`) |

### 3. Composition / framing

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| CF-1 | P1 | Gameplay chase camera sits high/far (`s2_gameplay_chase_frame450.png`): hero and campfire are small near screen center and foreground ground dominates. | Lower/closer chase framing (~height 7.2, back 10.8, look 0.65, smoothing 31 q8) so hero/campfire fill more of the frame with layered forest behind. | Stage 1 (T013–T014) | resolved (`m9_s1_gameplay_near_normal_frame450.png`, `m9_s1_gameplay_near_normal_frame060.png`) |
| CF-2 | P2 | Menu diorama orbit is wider/higher (`s2_mode_select_frame020.png` shows campfire small at right edge); reference diorama is a centered, close, readable campfire island (`enviroment.jpeg`). | Lower/closer menu orbit (~radius 10.2, height 4.7, look 1.35, shift 6.0) while preserving menu readability and 4:3 layout. | Stage 1 (T013–T014) | resolved (`m9_s1_mode_select_frame020.png`) |
| CF-3 | P2 | Showcase windows cover hero/enemy/campfire close-ups but lack a wider forest/campfire establishing shot. | Retain M8 showcase windows (150/60, 420/30, 540/60) and add a wider campfire/forest window after tick 600 (~start 600, span 90, radius 7.8, height 3.4, look 1.2). | Stage 1 (T013–T014) | resolved (`m9_s1_showcase_forest_frame675.png`) |

### 4. Background depth

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| BD-1 | P1 | Beyond the single pine ring the horizon is flat black with no ridge/tree-line silhouettes (`s2_gameplay_chase_frame450.png`, `s2_campfire_orbit1_frame560.png`). | 24 deterministic `DECOR_RIDGE` conifer/ridge silhouettes at `0.98..1.35 * half` using `VISUAL_ROLE_FOREST_RIDGE`, no glow, grounding on an extended visual ground plane (`±44.0`). | Stage 1 (T010–T012) | resolved (`m9_s1_gameplay_far_normal_frame300.png`, `m9_s1_showcase_forest_frame675.png`) |
| BD-2 | P1 | Fog/depth falloff is shallow and the ground edge/backdrop reads flat; references use cool misty depth separation (`enviroment.jpeg`, `enemies in enviroment.jpeg`). | Fog `FOG_START_DIST 12.0` / `FOG_END_DIST 38.0`, deeper cool ambient/fog/clear; verify three readable depth layers (understory/mid wall/ridge) and open lanes. | Stage 1 (T013–T014) | resolved (`m9_s1_gameplay_near_normal_frame060.png`, `m9_s1_gameplay_far_normal_frame300.png`) |
| BD-3 | P2 | Ridge bases would float if drawn beyond the playable ground extent. | Extend visual ground/backdrop to `PLATFORM_GROUND_VISUAL_HALF_EXTENT 44.0` beyond unchanged playable `world_half_size=30`, with no gameplay/telemetry change. | Stage 1 (T012) | resolved (`m9_s1_showcase_forest_frame675.png`, `m9_s1_gameplay_far_normal_frame300.png`) |

### 5. Environment detail / integration

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| ED-1 | P1 | Ground dressing is sparse and reads as individual floating props (logs, rocks, mushrooms); references integrate logs/rocks/grass/ferns into the ground plane (`enviroment.jpeg`, `hero in enviroment.jpeg`). | Raise `MAX_DECOR 192` / target `180` with 72-slot mixed scatter including ferns; keep all existing 7 decor models and inner/mid/outer band rules. | Stage 1 (T010–T012) | resolved (`m9_s1_campfire_closeup_frame560.png`, `m9_s1_gameplay_far_normal_frame300.png`) |
| ED-2 | P2 | New ridge/fern kinds must render safely in both textured and forced-fallback paths. | `DECOR_RIDGE` stacked dark conifer tiers; `DECOR_FERN` low understory clump; unknown-kind handling preserved; fallback draws flat stable blocks/colors with no crash. | Stage 1 (T011–T014) | resolved (`m9_s1_showcase_forest_frame675.png`; fallback `m9_s1_fallback_menu_frame020.png`, `m9_s1_fallback_gameplay_frame060.png`) |
| ED-3 | P3 | Reference ground shows small debris/pebbles; game uses fixed decorative props only. | Deferred: no new textures or arbitrary ground debris geometry; scatter density and understory clumps are the bounded M9 response. | — | deferred (fixed-count/no-new-texture guardrail) |

### 6. UI integration

| ID | Pri | Gap (M8 evidence) | Target outcome | Stage | Status |
|----|-----|-------------------|----------------|-------|--------|
| UI-1 | P1 | Mode-select/pause/game-over panels are flat dark rectangles with uniform thin borders and weak hierarchy (`s2_mode_select_frame020.png`, `s2_pause_frame620.png`, `s2_game_over_frame2874.png`). | One ember-lit pixel-interface language: `UI_PANEL` fills, `UI_PANEL_EDGE`/`UI_ACCENT` borders, accent strips/left bars, title/label/hint scale hierarchy, selected/unselected states, 4:3-safe layout. | Stage 2 (T016–T019) | resolved (`m9_s2_mode_select_survival/chill/hardcore_frame005/015/025.png`, `m9_s2_pause_chill/hardcore/survival_frame455/5070/7370.png`, `m9_s2_gameover_chill/hardcore/survival_frame4835/7100/10120.png`) |
| UI-2 | P1 | No current-mode label on HUD/pause/game-over; players cannot tell Survival/Chill/Hardcore after selection. | Show `MODE: <name>` from `game_mode_info(es->mode)->name` on HUD `(16,16)`, pause centered `y=168`, and game-over MODE row; all three modes update after selection/restart/mode change. | Stage 2 (T020–T022) | resolved (`m9_s2_hud_chill/hardcore/survival_frame425/5200/7500.png`, pause frames 455/5070/7370, game-over frames 4835/7100/10120) |
| UI-3 | P1 | Carried wood is shown only as small `0/3` text; hero does not visibly carry exact sticks (`s2_gameplay_chase_frame450.png`, `s2_low_fuel_frame2550.png`). | Read-only carried bundle on hero: hidden at 0, exact 0/1/2/3 for default limit 3, readable 1–4 sticks with pale cut-end accents, updates immediately on pickup/stoke/theft/restart/mode change. | Stage 2 (T020–T023, T025) | resolved for pickup/stoke/restart (`m9_s2_bundle0/1/2/3_chase_frame060/110/220/290.png`, `m9_s2_bundle0/1/2/3_closeup_frame085/130/245/300.png`, `m9_s2_bundle0_restart_chill_frame560.png`); theft shrink verified in Stage 3 |
| UI-4 | P2 | Interaction affordances are minimal: no separate pickable-vs-decoration cue, no in-range target highlight, no prompt/feedback slots (`s2_gameplay_chase_frame060.png`). | Pickable cue/glint distinct from decor, in-range target highlight, prompts `A: PICK UP` / `A: STOKE` / `CARRY FULL`, immediate HUD feedback `+1 WOOD` / `STOKED` / `STOLEN!`, plus theft feedback visible in HUD. | Stage 3 (T033–T039) | resolved (`m9_s3_target_pickup_prompt_frame10250.png`, `m9_s3_pickable_vs_decor_frame10315.png`, `m9_s3_feedback_plus1wood_1of3_frame10261.png`, `m9_s3_stoked_chill_frame421.png`, `m9_s3_carry_full_frame10530.png`, `m9_s3_theft_closeup_stolen_2of3_frame10747.png`, `m9_s3_theft_second_1of3_frame10947.png`, `m9_s3_theft_third_0of3_frame11143.png`; cooldown hold `m9_s3_cooldown_hold_2of3_frame10790.png`, prompt hidden at cap `m9_s3_carry_limit_3of3_frame10361.png`) |
| UI-5 | P2 | Fallback frames (`s2_fallback_*`) are primitives-only; UI polish must not leak textured helpers into fallback. | Forced-fallback build (`make capture-fallback`) stays primitive, legible, playable; no new textured helper calls when textures/UI unavailable. | Stage 2 (T025) | resolved (`m9_s2_fallback_menu/gameplay_frame020/060.png` byte-identical to Stage 1 hashes, `m9_s2_fallback_pause_frame560.png`, `m9_s2_fallback_gameover_frame2880.png`) |

## Stage handoff notes

- **Stage 1** resolves SD-1..3, FC-1..4, CF-1..3, BD-1..3, ED-1..2 and
  updates statuses with after-capture references under
  `specs/009-mood-ui-gameplay-polish/captures/`.
- **Stage 2** resolves UI-1..3, UI-5 and updates statuses with after-capture
  references.
- **Stage 3** resolves UI-4 and verifies theft/bundle shrink, prompts,
  feedback, balance pacing, and full evidence.
- ED-3 remains `deferred` with rationale; no new textures or third-party
  assets are introduced.
