# Feature Specification: M7 — Visual Identity Pass

**Feature Branch**: `007-visual-identity-pass`

**Created**: 2026-12-22

**Status**: Draft

**Input**: User description: "M7 Visual Identity Pass: give the game the warm fire-lit low-poly pixel-textured look inspired by the NightFire reference, with a hero campfire, chunky environment silhouettes, pixel UI, cinematic camera and atmosphere while keeping gameplay and M1–M6 behavior unchanged."

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Ember-lit night atmosphere at first glance (Priority: P1)

As a player, I want the clearing to immediately read as a warm, fire-lit night scene with a living campfire at its center, so that the game feels atmospheric and intentional instead of like a placeholder primitive demo.

**Why this priority**: The campfire and warm/cool contrast are the defining visual signature of the target look and the largest single visual improvement. Without them, the rest of the art pass has nothing to anchor to.

**Independent Test**: Boot a session (or mode-select screen) on the target display and capture a gameplay frame; verify the campfire is the brightest visual anchor with a visible stone ring, crossed logs, flame, embers, and glow, while unlit ground and background fall into deep blue-black and the player/wood/enemies remain readable. Verify via host tests that gameplay telemetry is unchanged.

**Acceptance Scenarios**:

1. **Given** an active session, **when** the scene is rendered, **then** the campfire shows a stone ring, crossed logs, a bright animated flame, rising embers, and a warm glow halo, and is the brightest object in the frame.
2. **Given** the same session, **when** the fire's fuel/light radius changes, **then** the visible firelight coverage and brightness follow the existing fuel-driven light while the campfire's flame/glow/ember motion stays subtle and presentation-only.
3. **Given** an unlit area away from the campfire, **when** it is visible on screen, **then** it reads as deep cool blue-black rather than flat gray or pure black, with no untextured white/gray placeholder surfaces.
4. **Given** a player and wood props in and out of firelight, **when** viewed from the gameplay camera, **then** the player's warm silhouette, wood props, and campfire remain distinguishable.
5. **Given** shadow enemies are alive, **when** they are on screen, **then** every alive enemy is still rendered as a dark silhouette with small glowing ember eyes, regardless of whether it is inside the fire's light radius.

---

### User Story 2 - Chunky pixel-textured low-poly world (Priority: P2)

As a player, I want the ground, fire, props, and characters to share a cohesive hand-made pixel-textured low-poly look, surrounded by deterministic night-forest dressing, so that the clearing feels like a complete diorama rather than a sparse test arena.

**Why this priority**: Textures, silhouettes, and edge dressing turn the raw scene into the reference-inspired look and make the clearing feel authored. It is independently valuable even before UI skinning.

**Independent Test**: Capture gameplay screenshots at two different world seeds and verify: (a) all visible gameplay surfaces use the palette-driven pixel-textured material set, (b) edge dressing is denser around the clearing perimeter and open near the fire, (c) the same seed produces the same decoration layout on repeated runs while a different seed varies it, and (d) host gameplay tests/telemetry are unchanged.

**Acceptance Scenarios**:

1. **Given** the ground, wood props, player, and enemies, **when** rendered, **then** each uses a palette-driven pixel-textured low-poly material with hard texel edges rather than a flat single-color cube.
2. **Given** the 60×60 clearing, **when** the scene is rendered, **then** deterministic non-gameplay decoration (blocky pines, bushes, rocks, grass tufts, mushrooms, and occasional lantern posts) frames the perimeter while keeping the area near the campfire open and gameplay objects unobscured.
3. **Given** the same world seed, **when** the scene is rendered twice, **then** the decoration layout is identical; **given** a different world seed, **then** the layout varies.
4. **Given** decorative objects and gameplay props, **when** gameplay runs, **then** decoration never affects collision, prop spawning, enemy spawning, fuel, scoring, or input handling.
5. **Given** a lantern post or ember, **when** rendered, **then** its glow is a visual accent only and does not change gameplay lighting rules or the number of gameplay-affecting lights.

---

### User Story 3 - Cohesive pixel UI and readable menus (Priority: P2)

As a player, I want the HUD, mode-select, pause, and game-over screens to use the same chunky pixel typography and warm cream/amber palette, with a clear compass back to the fire, so that menus and gameplay feel like one product.

**Why this priority**: M6 adds mode-select, pause, and game-over screens; if they keep the default system-font look, the new flow will feel disconnected from the visual identity. It is independently testable on any screen.

**Independent Test**: Navigate HUD, mode select, pause, and game over in host/Dolphin and verify the pixel UI skin, palette, selection highlight, and compass indicator; verify all menu navigation still works with D-pad/buttons and that all displayed strings still come from existing core formatters.

**Acceptance Scenarios**:

1. **Given** an active session, **when** the HUD is shown, **then** it uses the chunky pixel typeface and cream/amber palette with the fuel bar top-center, timer and best time top-right, and carried wood indicator bottom-left.
2. **Given** the mode-select screen, **when** it appears, **then** it shows a styled title and stacked mode cards/panels with each mode's name, short description, best time, and a clear orange selection highlight on a dark translucent panel.
3. **Given** the pause or game-over screen, **when** it appears, **then** it matches the same pixel panel/typography/selection language, clearly shows the active selection, and remains fully navigable with the existing D-pad/button controls.
4. **Given** the player moves far from the campfire, **when** the distance threshold is exceeded, **then** a small compass indicator points toward the campfire and fades with distance; it has no gameplay effect.
5. **Given** the pixel text renderer is unavailable, **when** the game runs, **then** the HUD falls back to the primitive fuel bar and the game remains playable without crashing or drawing garbage.

---

### User Story 4 - Cinematic camera and living scene (Priority: P3)

As a player, I want a smooth, cinematic camera in play and around the campfire on menus, with subtle fire motion and atmosphere effects, so that the scene feels alive without hurting readability, performance, or determinism.

**Why this priority**: Camera feel and animation are the final polish layer. They build on the hero campfire and textured scene and are independently verifiable via frame captures and timing checks.

**Independent Test**: Capture frame sequences for gameplay, mode select, pause, and game over; verify soft chase-camera follow, slow menu orbit around the campfire, frozen scene motion while paused, subtle deterministic flame/ember/flicker motion, and stable frame pacing. Verify repeated captures with identical seed/input match.

**Acceptance Scenarios**:

1. **Given** an active session, **when** the player moves, **then** the camera follows with soft lag from a closer 3/4 chase angle while keeping the player, campfire area, and nearby threats readable.
2. **Given** the mode-select screen, **when** it is idle, **then** the camera slowly orbits/frames the lit campfire behind the menu without clipping through geometry or making menu text hard to read.
3. **Given** a paused session, **when** paused, **then** scene animation and camera motion freeze while the pause menu remains responsive; **given** game over, **then** the camera/overlay present a clear end-of-session frame.
4. **Given** the same seed and input sequence, **when** two frame captures are compared, **then** flame, ember, flicker, and camera presentation match; no wall-clock timing is used for presentation motion.
5. **Given** a 60-second session with maximum visible props/enemies/sparks, **when** rendered on the target hardware, **then** simulation stays at 60 Hz with no sustained frame drops from the visual pass.

---

### Edge Cases

- What happens when the pixel font or a texture asset cannot be loaded? The game must fall back to a flat palette color / primitive HUD bar and remain playable without crashing or drawing garbage.
- What happens when the player is far from the fire in near-total darkness? The player's warm silhouette must remain readable, and the compass indicator must guide the player back toward the campfire.
- What happens when the campfire fuel is very low? The firelight radius/intensity shrinks per core rules, while the flame/ember presentation dims gracefully and does not vanish before the session ends.
- What happens when an enemy is destroyed? Its body and ember eyes disappear on the same frame; no stale glow remains.
- What happens when many enemies overlap? Each alive enemy still reads as a dark silhouette; eye glows do not obscure HUD text or the player.
- What happens when decoration would overlap a gameplay prop, enemy, or the campfire? Decoration must avoid gameplay-critical space or be visually subordinate so pickups/enemies remain readable.
- What happens when the camera transitions between mode select, playing, paused, and game over? Camera state resets/snaps cleanly without a wild sweep across the scene; paused/game-over frames remain stable.
- What happens when pausing mid-animation? Scene animation freezes with the simulation; menu selection highlight remains visible and responsive.
- What happens on a TV with different gamma/contrast? The palette must keep the fire-lit center, dark edges, and cream text legible; final tuning is verified on real hardware.
- What happens if a future mode adds/removes enemies or props? The visual pass reads existing core state and adapts without hardcoding a single mode's counts.
- What happens when a screen has no gameplay entities yet (boot/mode select)? The campfire/menu framing must still render a complete, attractive scene without requiring `visible_count > 0` to draw the menu backdrop.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-048**: The game MUST adopt an "Emberlight Low-Poly" visual identity: warm orange/amber firelight against deep cool blue-black night shadows, with a fixed palette-driven look across the scene and UI.
- **FR-049**: The campfire MUST be presented as the hero prop with a stone ring, crossed logs, a visible animated flame, rising embers, and a warm glow halo; it MUST remain the brightest visual anchor and MUST continue to follow the core fuel-driven light radius/intensity.
- **FR-050**: Ground, wood props, player, and enemies MUST use palette-driven, hand-made pixel-textured low-poly materials with hard texel edges; untextured flat single-color placeholder cubes and pure gray/white surfaces MUST NOT appear in the final scene.
- **FR-051**: The player MUST have a layered, readable warm-accented silhouette; every alive enemy MUST remain drawn as a near-black silhouette with small ember eyes regardless of light radius, preserving existing enemy visibility rules.
- **FR-052**: The clearing MUST include deterministic, non-gameplay environment dressing (blocky pines, bushes, rocks, grass tufts, mushrooms, and occasional lantern posts) that frames the perimeter, keeps the campfire area open, varies with `world_seed`, and never affects gameplay state, collision, spawning, fuel, scoring, or RNG.
- **FR-053**: The scene MUST include atmosphere effects that sell the night look: vignette/darkened edges, distance fog or darkening, additive fire/ember/eye glows, and subtle flame/firelight flicker; effects MUST be presentation-only and MUST NOT alter gameplay lighting rules or core values.
- **FR-054**: The HUD, mode-select, pause, and game-over screens MUST use a cohesive chunky pixel typeface and cream/amber-on-dark palette, with the fuel bar top-center, timer/best time top-right, carried wood bottom-left, styled mode cards, and clear orange selection highlights.
- **FR-055**: All HUD/menu text MUST continue to come from the existing core formatters; the visual pass MUST NOT re-implement or change fuel/time/best/record arithmetic in the presentation layer.
- **FR-056**: Menu navigation MUST remain D-pad/button based and must not require IR pointing or a Nunchuk stick; all M6 mode-select/pause/game-over actions MUST remain available and visually clear.
- **FR-057**: A small compass indicator MUST point toward the campfire when the player is beyond a presentation threshold, fading with distance, derived only from read-only player and campfire positions, with no gameplay effect.
- **FR-058**: The playing camera MUST use a soft-follow 3/4 chase framing; mode-select MUST use a slow cinematic orbit/push-in around the campfire; paused and game-over frames MUST remain stable, with clean transitions and no wild camera sweeps.
- **FR-059**: Presentation animation (flame, embers, flicker, camera motion) MUST be deterministic and tick-derived, using no wall-clock reads, no core RNG, and no writes to `ElephantState`/`GoldfishContext`; identical seed/input sequences MUST produce identical presentation frames.
- **FR-060**: The visual pass MUST preserve M1–M6 gameplay, balance, modes, flow, persistence, and controls unchanged; existing host tests and boundary guards MUST remain green, and platform code MUST make no heap calls and read core state only.
- **FR-061**: The visual pass MUST maintain the 60 Hz simulation/render target on Wii hardware and degrade gracefully if the pixel font or a visual resource is unavailable (primitive fuel bar / flat palette fallback, no crash, no garbage).
- **FR-062**: All new visual assets (textures, font/glyphs, models/geometry, any audio if added) MUST be original or clearly licensed (CC0/OFL), with credits recorded; no code, assets, fonts, or audio may be copied from the reference repository.
- **FR-063**: The M7 acceptance suite MUST include deterministic frame/screenshot captures for campfire close-up, gameplay chase view, mode select, pause, and game over, plus host/boundary regression runs confirming no gameplay changes.

### Key Entities

- **Visual palette/theme**: Fixed named color roles (night void, cool shadow, ambient night, firelit ground, fire orange/amber/core, wood, stone, player accent, enemy body/eyes, UI cream/accent) shared by scene and UI.
- **Presentation state**: Transient camera smoothing, menu orbit phase, animation phase, and visual-only effects; lives only in the presentation layer and is never persisted or written into EGM state.
- **Environment dressing set**: Deterministic, non-gameplay decorative objects derived from `world_seed`; presentation-only, no collision or gameplay effect.
- **Visual asset set**: Original/licensed pixel textures, font/glyph atlas, low-poly primitive compositions, and credits manifest.
- **Acceptance capture set**: The five required screenshots/frame sequences used to verify the visual identity on Dolphin/real Wii.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-029**: A first-glance gameplay screenshot on the target display immediately reads as a warm fire-lit night clearing: the campfire is the brightest anchor, the center is warm orange/amber, the edges are deep cool blue-black, and player, wood, and enemies are distinguishable.
- **SC-030**: The campfire shows stone ring, crossed logs, flame, embers, and glow; changing fuel visibly changes firelight coverage/brightness while host telemetry confirms zero gameplay drift.
- **SC-031**: Acceptance screenshots contain zero flat single-color placeholder cubes or pure gray/white untextured surfaces on gameplay objects; all surfaces follow the palette-driven pixel material set.
- **SC-032**: Two runs with the same world seed produce identical decoration layout and identical presentation frames; a different seed produces a visibly different layout; host gameplay telemetry is unchanged by decoration.
- **SC-033**: HUD, mode select, pause, and game over all use the pixel UI skin, remain navigable in the same or fewer inputs as M6, and display every existing M6 string/option without loss.
- **SC-034**: The compass appears only when far from the campfire, points toward it, fades with distance, and never changes gameplay state.
- **SC-035**: Camera and fire animation are deterministic across repeated captures; pause freezes scene motion; menu orbit and chase camera show no clipping or wild transitions in the acceptance captures.
- **SC-036**: A 60-second maximum-entity session holds the 60 Hz target on Dolphin/real Wii with no sustained frame drops, and all existing host tests plus boundary guards pass with no M1–M6 regressions.
- **SC-037**: Asset provenance is 100% documented: every texture/font/model is original or CC0/OFL with credits, and zero reference-repository assets are present.

## Assumptions

- M7 is a presentation-only milestone layered after M6: it assumes M6 mode-select/pause/game-over flow exists (or is being implemented in parallel) and does not change any M1–M6 gameplay rules, balance, persistence, or controls.
- Target output is the Wii's standard 4:3 display mode; 16:9-specific layout is out of scope for M7.
- The look is achieved with palette-driven low-poly primitives, small nearest-filtered pixel textures, additive/alpha overlays, vignette, and fog/darkening; shaders, full-screen post-processing, and low-resolution render targets are not required for acceptance (a low-res target may be tested later only if it fits the frame budget).
- The reference repository is inspiration only (no license found); all M7 assets are original or CC0/OFL and recorded in a credits manifest.
- No new audio is required for M7; existing M4 audio behavior is preserved, and optional ambience/UI-click polish is deferred.
- Presentation state (camera, animation phase, visual decor) is platform-local and never stored in Elephant/Goldfish; if deterministic decoration ever needs core sharing, it will be added as pure tested core data in a later change.
- Hardware/TV gamma tuning and final screenshot sign-off are manual on Dolphin and real Wii; deterministic frame dumps and host tests cover the automatable checks.
- M7 conforms to Constitution v1.0.1: EGM separation (I), host-testable core (II), deterministic 60 Hz simulation (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).
