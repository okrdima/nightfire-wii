# Feature Specification: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature Branch**: `009-mood-ui-gameplay-polish`

**Created**: 2026-12-27

**Status**: Draft

**Input**: User description: "I already tested and think that the captures still don't feel close enough to the inspiration mood; we can compare them side-by-side and define a new scope (e.g., denser silhouettes, stronger fire contrast, more varied forest framing). Let's create M9 because I have also a few improvements by gameplay and view. Use skill speckit-specify for polishing UI." Clarified: gameplay = balance/pace tuning (enemy pressure, fuel drain, mode differences, rule changes), monsters currently just follow and should steal one carried stick when they catch the player, pickup/stoke feedback, input/interaction clarity, quality-of-life, and making pickable wood clearly distinct from decoration; view = a more user-friendly interface, showing the current mode text, and the hero visibly carrying picked-up sticks like in the inspiration flow.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Reference-mood visual polish closes the gap to the inspiration images (Priority: P1)

As a player, I want the campfire clearing, forest framing, and night atmosphere to feel noticeably closer to the supplied reference mood, so the game reads as an authored, atmospheric low-poly night-forest experience instead of a sparse dark arena with a fire in the middle.

**Why this priority**: The user has already reviewed the M8 captures and judged the mood gap significant enough to justify a new milestone. Visual polish is the primary value of M9 and can be delivered and verified independently through deterministic captures and side-by-side comparison.

**Independent Test**: Compare the M8 baseline captures against the six inspiration reference images in a documented side-by-side review, then capture the same screen set after M9: campfire close-up, gameplay chase near/far from fire, low-fuel, mode select, pause, and game over. Verify denser layered silhouettes, stronger warm-fire/cool-night contrast, more varied forest framing and depth, and unchanged deterministic/fallback/performance behavior.

**Acceptance Scenarios**:

1. **Given** the current M8 capture set and the six reference images, **when** the visual review is performed, **then** concrete gaps are recorded for silhouette density, firelight contrast, forest framing/composition, background depth, ground/environment detail, and UI integration, with each gap marked resolved or explicitly deferred in final evidence.
2. **Given** a gameplay chase or mode-select view, **when** the polished scene renders, **then** the forest reads as multiple overlapping depth layers (near foreground silhouettes, midground tree wall, far dark pine ridge) instead of a thin ring of isolated trees, while the playable clearing and lanes remain open and readable.
3. **Given** a lit campfire, **when** the scene renders, **then** the warm orange/amber pool is visibly stronger and richer against deeper cool blue-black surroundings, faceted surfaces show clearer highlight/shadow separation, and the campfire remains the brightest visual anchor without washing out HUD, hero, pickups, or enemies.
4. **Given** the menu diorama, gameplay chase, and showcase orbit, **when** their compositions are compared, **then** the framing varies intentionally (different foreground/background layering and fire placement) while keeping the campfire and gameplay action readable and clip-free.
5. **Given** identical seed and inputs, **when** two cold-boot runs are captured, **then** every valid overlapping frame is identical; paused and game-over frames remain frozen.
6. **Given** maximum entities for 60 seconds, **when** the polished scene runs, **then** the experience maintains full target speed without sustained frame drops, and the fallback path remains playable with no crash or garbage rendering.
7. **Given** any M9 visual change, **when** gameplay runs, **then** collision, spawns, fuel, scoring, controls, persistence, and simulation telemetry remain unchanged.

---

### User Story 2 - Cohesive UI polish across every screen (Priority: P1)

As a player, I want the menu, HUD, pause, and game-over screens to look like one polished ember-lit night-forest interface, so information is clearer at a glance and the UI no longer feels like a separate generic overlay.

**Why this priority**: The user explicitly requested UI polishing for M9. UI is visible on every screen and can be iterated independently of gameplay changes through deterministic screen captures and readability checks.

**Independent Test**: Capture mode select, gameplay HUD at normal and low fuel, pause, game over, and fallback screens; verify consistent visual language, clear hierarchy, legible cream-on-dark text, clean 4:3 alignment, no clipping/overlap, unchanged screen flow/items, and identical repeated frames.

**Acceptance Scenarios**:

1. **Given** the mode-select screen, **when** it renders, **then** the three mode cards, title, hints, and selected state share a consistent ember-lit panel/typography treatment with clear emphasis and readable spacing against the campfire diorama.
2. **Given** active gameplay, **when** the HUD renders, **then** fuel value/bar, timer/status, current mode, carried-wood count, and compass/feedback elements form a clean hierarchy with legible contrast, consistent alignment, and no obstruction of the hero, campfire, pickups, or enemies.
3. **Given** pause or game-over, **when** the overlay renders, **then** the panel treatment matches the rest of the UI, the required items and result values remain clear, and the dimmed frozen scene stays visible around it.
4. **Given** long values or mode names (for example a long best time or two-word labels), **when** the screen renders at 4:3, **then** text fits without clipping, overlap, or ellipsis ambiguity.
5. **Given** UI-only animation or styling, **when** the same frame/tick is rendered twice, **then** UI output is identical; **when** paused or game over, **then** UI animation does not advance past the frozen state.
6. **Given** missing textures or font atlas, **when** the fallback is active, **then** the primitive fallback HUD still renders cleanly with no reliance on the polished UI skin.
7. **Given** UI polish, **when** any screen is compared to the previous milestone, **then** controls, mode names, menu item counts, and gameplay information remain available; all displayed strings continue to come from existing game data/formatters.

---

### User Story 3 - Gameplay balance, enemy theft, and interaction clarity (Priority: P2)

As a player, I want enemies to become a real risk that steals one carried stick when they catch me, the fuel/enemy pressure and mode pacing to feel deliberate, and pickups/stoking to give clear feedback with pickable wood unmistakable against decoration, so the survival loop feels fair and understandable.

**Why this priority**: The user identified that enemies currently only follow, that balance/pace and mode differences need rethinking, and that pickable wood versus decoration is often confusing. This is the core gameplay value of M9 and is independently testable through deterministic host simulations and gameplay captures.

**Independent Test**: Run scripted deterministic sessions: let an enemy catch a player carrying sticks and verify exactly one stick is stolen with a protection window and visible/audible/HUD feedback; repeat with zero carried sticks and overlapping enemies; compare no-input and scripted pacing across Survival, Chill, and Hardcore; verify pickable props are visually distinct from decoration both at rest and in pickup range, and that pickup/stoke produce clear feedback. Run all prior regression tests.

**Acceptance Scenarios**:

1. **Given** a test session with a defined balance profile, **when** no-input runs are compared across Survival, Chill, and Hardcore, **then** each mode shows its documented distinct fuel-drain/enemy-pressure behavior (Chill remains enemy-free and relaxed, Survival is the baseline, Hardcore is harsher), with the before/after tuning recorded in evidence.
2. **Given** an alive enemy reaches a player carrying at least one stick, **when** the catch occurs, **then** exactly one carried stick is stolen, carried count decreases by one without going below zero, and the theft is communicated through visible/audible/HUD feedback.
3. **Given** an enemy catch when the player carries zero sticks, **when** the catch occurs, **then** the count remains zero and no invalid negative state is produced; **given** multiple enemies catch in the same moment, **then** at most one stick is stolen per catch/protection window with deterministic selection.
4. **Given** a catch just occurred, **when** the player remains near enemies, **then** a short protection/recovery window prevents instant repeated theft, and the rule is deterministic from tick/input state; pause and game-over freeze theft state, and restart clears it.
5. **Given** a pickable branch or log is visible, **when** the player looks at it near decoration, **then** it is clearly distinguishable from fallen decorative logs, bark, grass, rocks, and lantern posts through silhouette/tint/highlight or another consistent cue.
6. **Given** the player is within interaction range, **when** a pickable or stoke target is available, **then** the target is highlighted and a clear prompt/feedback indicates whether the action will pick up or stoke; pickup/stoke updates HUD/carried feedback and sparks/audio immediately.
7. **Given** any M9 balance or enemy-theft change, **when** the simulation runs, **then** it remains deterministic for identical seed/input, respects persistent/per-frame state separation, and every intentionally changed rule or tunable is documented with tests.

---

### User Story 4 - User-friendly interface, current-mode indicator, and carried-wood visibility (Priority: P2)

As a player, I want the interface to be easier to understand, to always see which mode I am playing, and to see the sticks I picked up visibly carried on the hero, so I know what is happening in the session and the world feels responsive.

**Why this priority**: The user defined "view" as a friendlier interface, requested a current-mode label, and asked for picked-up sticks to be visibly carried by the hero like the inspiration flow. This complements UI polish and gameplay feedback and is independently verifiable through captures and HUD checks.

**Independent Test**: Capture mode select, active gameplay in each mode, pickups (0, 1, and carry-limit sticks), stoke, theft, pause, and game over. Verify the current mode name is readable during active play and relevant overlays, action prompts/hints make controls understandable, and the hero's carried bundle changes immediately and clearly with pickup/stoke/theft while remaining deterministic and read-only from gameplay state.

**Acceptance Scenarios**:

1. **Given** an active session in Survival, Chill, or Hardcore, **when** the gameplay HUD renders, **then** the current mode name is clearly visible at all times and updates correctly after selecting a mode, restarting, or returning to mode select.
2. **Given** pause or game-over, **when** the overlay renders, **then** the current mode is identifiable there as well, and mode text fits without clipping or overlap.
3. **Given** the player is on mode select, gameplay, pause, or game over, **when** the interface is reviewed, **then** control hints, selectable choices, current selection, fuel/timer/carry status, and available actions are easier to understand than the M8 baseline, with clear focus/selection cues and no hidden essential information.
4. **Given** the hero picks up a stick, **when** the next frame renders, **then** the hero visibly carries the additional stick/bundle in normal gameplay view and close-up; the visible count matches the carried count up to the carry limit.
5. **Given** the hero stokes the fire, loses a stick to an enemy, restarts, or switches mode, **when** the scene updates, **then** the carried bundle shrinks or resets immediately to match the new carried count, is fully hidden at zero, and never shows stale sticks.
6. **Given** the same seed/input/tick, **when** two runs render, **then** the carried bundle, mode label, prompts, and all interface presentation are identical; pause/game-over freeze them consistently.
7. **Given** missing textures/font, **when** fallback renders, **then** essential HUD information remains playable via the existing primitive fallback without crashes or reliance on new visual assets.

---

### Edge Cases

- Denser forest silhouettes or added foreground framing could block the gameplay camera, hide pickups/enemies, or clip through the camera during motion; layering must preserve readable lanes and avoid camera intersection.
- Stronger firelight, embers, smoke, or glow could wash out the HUD or hide silhouettes; low-fuel and game-over states must remain coherent and never let the lantern outshine a lit campfire.
- More varied composition across menu/gameplay/showcase could make capture frame numbers ambiguous; frame mapping and camera constants must be recorded and verified empirically.
- Enemy catch/theft when carrying zero sticks must not create negative counts or phantom visuals; multiple simultaneous enemies must not drain the whole bundle in one instant; pause/game-over must freeze catch/cooldown state; restart must reset it.
- Theft could occur near a pickup or stoke action on the same tick; action order must be deterministic and documented so pickup/stoke/theft results are reproducible.
- Rebalancing enemy pressure, fuel drain, or mode differences could make a mode trivially easy or unfair; tuning must be evidenced by scripted pacing checks and must not silently change untouched rules.
- Pickable wood must stay distinguishable from decorative logs/branches/bark/grass/rocks/lanterns at normal distance and in dark/light edge cases; highlights or prompts must not obscure enemies or clutter the HUD.
- Hero carried-bundle visuals must stay readable at zero, one, and carry-limit counts, not cover the hero's facing/lantern, and update cleanly after theft or stoke.
- Mode label and longer strings (mode names, timers, best times, control hints) must fit at 4:3 without clipping/overlap and remain readable at low fuel/game over.
- UI text/values at boundary lengths or on different TV overscan/gamma must not clip, overlap, or lose contrast.
- Pause/game-over freeze must include any new UI decoration/animation and carried-bundle animation; menu must still show no player lantern light or gameplay entities.
- Different world seeds must vary decoration/framing deterministically without changing collision, spawns, scoring, or gameplay state.
- Failed/unavailable textures or font must take the existing flat/primitive fallback without invoking new polished-path assets or crashing.
- Any gameplay change that touches persistent or per-frame state must keep their strict separation and deterministic replay valid; view-only changes must never mutate gameplay state.
- If real Wii hardware is unavailable, hardware sign-off must be recorded as pending rather than assumed.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-079**: M9 MUST begin with a documented side-by-side visual review of the current captures against the six inspiration references, producing a prioritized gap list covering silhouette density, fire contrast, composition/framing, depth/environment detail, and UI integration; the reference images remain aesthetic-only and are never loaded, shipped, or copied.
- **FR-080**: The polished forest MUST present denser layered silhouette depth around the clearing (near foreground elements, denser midground pine wall, distant dark ridge/backdrop) with varied tree heights/scales/overlap and richer understory/border dressing, while keeping the playable center and gameplay lanes clear and navigable.
- **FR-081**: The polished lighting MUST strengthen warm orange/amber firelight against deeper cool blue-black ambient/distance falloff, improve facet highlight/shadow separation, and enrich embers/smoke/glow while keeping the campfire the brightest anchor when lit, respect fuel-driven scaling, keep the hero lantern subordinate, and never obscure HUD, pickups, hero, or active enemies.
- **FR-082**: The polished scene composition MUST provide more varied, intentional framing across menu, gameplay, and close-up showcase views through layered foreground/midground/background placement and different fire/clearing placement where appropriate, without camera clipping or losing gameplay readability.
- **FR-083**: All M9 visual assets and polish MUST remain original procedural project work: no inspiration image pixels, models, code, or unlicensed third-party assets may be copied into the game; any new textures/models/UI artwork must be deterministic and recorded in credits/provenance.
- **FR-084**: UI polish MUST apply one cohesive ember-lit night-forest visual language across mode select, gameplay HUD, pause, game over, and feedback/overlay elements: consistent typography hierarchy, spacing/alignment, panel/card/border treatment, warm accent usage, clear selected/highlight states, and improved readability of fuel, timer/status, current mode, carry, best-time, and record information.
- **FR-085**: UI polish MUST preserve the existing 4:3 layout, pixel-font visual identity, and text sourced from existing game data/formatters; mode names, menu item counts, pause/game-over item counts, controls, and screen flow MUST remain unchanged unless explicitly approved; text at boundary lengths must not clip or overlap.
- **FR-086**: UI polish MUST be presentation-only and deterministic: no new persistent or per-frame gameplay state, no dependence on wall-clock time or gameplay randomness, no gameplay/telemetry drift, freeze behavior preserved on pause/game-over, and fallback primitive HUD remains intact when textures/font are unavailable.
- **FR-087**: M9 MUST rethink and tune balance/pace — enemy pressure, fuel drain pacing, and mode differences — so the three modes remain meaningfully distinct and the survival loop feels deliberate; all changed tunables/rules MUST be documented before/after, deterministic, host-tested, and justified by scripted pacing checks without unintended changes to untouched rules.
- **FR-088**: Enemies MUST gain a deterministic catch/theft behavior: when an alive enemy catches the player who carries at least one stick, exactly one carried stick is stolen (never below zero), with visible/audible/HUD feedback and a short protection/recovery window so overlapping enemies cannot instantly drain the bundle; catching a player with zero sticks steals nothing, pause/game-over freeze the behavior, restart resets it, and the catch rule is deterministic from seed/input state.
- **FR-089**: Pickable wood MUST be clearly distinguishable from decorative logs, branches, bark, grass, rocks, and lantern posts through a consistent visual cue; when in interaction range, the current target MUST be highlighted with a clear pickup-or-stoke prompt, and pickup/stoke MUST produce immediate HUD/count feedback plus existing spark/audio feedback.
- **FR-090**: The interface MUST be more user-friendly: active gameplay MUST visibly show the current mode name (Survival, Chill, or Hardcore), pause/game-over MUST keep the current mode identifiable, and control hints, selection/focus cues, action prompts, and status information MUST be clearer and easier to understand at 4:3 without obscuring the scene.
- **FR-091**: The hero MUST visibly carry picked-up sticks like the inspiration flow: the visible stick/bundle count updates immediately with carried count on pickup, stoke, enemy theft, restart, and mode change, matches the carried amount up to the carry limit, is fully hidden at zero, remains readable from the normal gameplay camera and close-up, and is derived read-only from gameplay state.
- **FR-092**: M9 MUST preserve all prior milestone behavior and acceptance: unchanged rules/telemetry except explicitly approved changes, all existing automated tests and architecture guardrails passing, the maximum-entity 60 Hz/performance target, fallback playability, deterministic repeated-capture matches, and frozen pause/game-over frames.
- **FR-093**: M9 acceptance MUST include a before/after capture set covering campfire close-up, gameplay chase (near and far from fire, normal and low fuel), mode select, pause, game over, and fallback; UI screens in each mode; pickups and hero carrying at zero/one/limit; enemy catch theft and stoke feedback; a side-by-side gap-resolution summary; a documented balance/mode-pacing diff; updated provenance/credits; and real-Wii status marked pass or pending.

### Key Entities

- **Inspiration gap review**: Prioritized comparison of the six reference images against current captures, recording specific mood/composition gaps and their resolution status.
- **Layered forest composition**: Presentation-only near/mid/far silhouettes and understory dressing that frame the clearing without affecting collision, spawning, or navigation.
- **Atmosphere tuning profile**: Presentation-only firelight/fog/vignette/ember/smoke/glow settings that scale deterministically with fuel and animation tick.
- **UI presentation skin**: Visual styling and layout of menu, HUD, pause, game-over, and feedback overlays, driven by read-only game state; no persistent storage.
- **Mode/balance profile**: Documented per-mode rules and tunables for fuel drain, enemy pressure, and mode differentiation; deterministic, session-scoped gameplay configuration.
- **Enemy catch/theft event**: Deterministic per-session gameplay interaction where a catching enemy removes one carried stick from the player under the protection-window rule, with feedback events and resettable state.
- **Pickable-vs-decoration cue**: Consistent visual highlight/prompt and feedback layer that distinguishes interactable wood from non-interactable environment decor.
- **Hero carried-wood presentation**: Read-only visual bundle/carried-stick geometry and updates derived from current carried count, shown on the hero at zero/one/limit and after theft/stoke.
- **Current-mode indicator**: Read-only UI text identifying the active mode during gameplay and relevant overlays.
- **M9 evidence capture set**: Deterministic before/after captures, side-by-side review notes, balance/mode comparison, and verification results for visual, UI, gameplay, and view polish.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-047**: The documented side-by-side review covers all six inspiration references and all six gap categories; 100% of accepted gaps are either resolved in final captures or explicitly deferred with rationale.
- **SC-048**: Final campfire, gameplay, and mode-select captures show at least three distinguishable depth layers, a clearly warm firelit center against cool dark edges, an unobstructed playable center, and a campfire that is the brightest anchor whenever lit across normal and low fuel.
- **SC-049**: UI review passes every required screen (mode select, gameplay HUD, pause, game over, fallback) with zero clipping/overlap at 4:3, readable contrast on all text, consistent styling across screens, and all required information present.
- **SC-050**: A documented before/after balance and mode-pacing review demonstrates distinct, measurable Survival/Chill/Hardcore behavior (Chill enemy-free and slower drain, Survival baseline, Hardcore harsher) with all changed tunables justified and all untouched rules/tests still passing.
- **SC-051**: Enemy catch/theft behaves deterministically in 100% of scripted theft tests: catch with N>0 sticks yields N-1, catch with 0 stays 0, overlapping catches lose at most one stick per protection window, pause/game-over freeze, restart resets, and each theft has clear feedback; pickup/stoke feedback and pickable-vs-decoration distinction are verified in captures.
- **SC-052**: Interface and carry-state review passes: current mode name is visible during active gameplay and identifiable on pause/game-over for all three modes; control/action prompts are clear; the hero's visible carried bundle matches carried count at zero, one, and carry limit across pickup/stoke/theft/restart with no stale visuals; all interface text fits at 4:3.
- **SC-053**: Two cold-boot capture runs are byte-identical over all valid overlapping frames; pause and game-over windows remain frozen; a 60-second maximum-entity session maintains full target speed (~60 updates per second) without sustained frame drops; fallback remains playable with no crash or garbage rendering.
- **SC-054**: Provenance is complete: all M9 textures, geometry, and UI artwork are original/project-licensed, credits are updated, and no inspiration-image bytes or third-party assets exist in source, generated data, or builds.

## Assumptions

- M9 builds on the accepted M8 visual/UI baseline and is a polish-plus-gameplay-improvements milestone, not a rewrite of the engine, art direction, or overall gameplay loop.
- The six inspiration images remain aesthetic reference only; M9 aims for a closer stylized approximation of their mood and composition, not pixel-identical reproduction.
- UI polish is a visual/hierarchy/readability restyle within the existing screens, labels, item counts, controls, and flow; new menu pages, modes, settings systems, or input remapping are out of scope unless explicitly added later.
- Gameplay changes are bounded to the user's requested direction: rethinking enemy pressure, fuel-drain pacing and mode differences, adding enemy catch/stick theft, and improving interaction feedback/clarity. Exact tunable values are deliberately left to planning/research and must be documented with before/after evidence.
- Enemy catch/theft steals from the current session's carried wood and never writes persistent save data; it does not add new enemy types, combat, or a separate health system. Existing contact/harass/session-end rules remain unless explicitly changed and documented in the balance pass.
- The visible hero carried bundle is derived read-only from the existing carried count; no new persistent inventory is added, and it must reflect theft/stoke/restart resets.
- The current-mode indicator and friendly interface cues are presentation-only and use existing mode/session state; the primitive fallback path remains the safety net when polished UI resources are unavailable.
- All visual polish must remain compatible with fixed 60 Hz simulation, deterministic capture verification, 4:3 output, fixed-cost procedural visual presentation, and the existing fallback path.
- Real-Wii hardware sign-off may be recorded as pending if hardware is unavailable; Dolphin verification is still required.
