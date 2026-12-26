# Feature Specification: M8 — Reference Art Upgrade

**Feature Branch**: `008-reference-art-upgrade`

**Created**: 2026-12-26

**Status**: Draft

**Input**: User description: "lets plan and and fix it in the specification. i agree with your notes but on the first stage i want hero and enemy and after that campfire + lighting + environment atmosphere"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Stage 1: Hero reads as the lantern-carrying woodsman (Priority: P1)

As a player, I want the hero to read as a chunky, faceted, lantern-carrying woodsman with a cap, orange parka, backpack, and carried wood, so the player character feels authored and matches the reference-inspired night-forest world instead of looking like a stack of placeholder boxes.

**Why this priority**: The hero is the object the player watches for the entire session and the main way facing and carry state are communicated. The user explicitly requested hero and enemy changes as the first stage, before campfire, lighting, and environment work.

**Independent Test**: Capture the hero close-up and in a normal gameplay chase frame from front, 3/4, side, and back views. Verify the cap, orange parka/collar, olive trousers with knee protection, boots, backpack with bedroll, hand lantern with warm glow, and carried wood bundle are all recognizable from gameplay distance. Run host tests and boundary checks to confirm no gameplay state or layout changed.

**Acceptance Scenarios**:

1. **Given** an active session, **when** the hero is viewed from the gameplay camera, **then** the silhouette clearly shows a stocky low-poly woodsman with a cap, layered orange parka, olive trousers, boots, and a backpack with a rolled bedroll.
2. **Given** the hero is seen from front, 3/4, side, or back, **when** facing changes, **then** the silhouette and lantern/backpack placement make facing direction obvious without relying on HUD arrows.
3. **Given** the hero carries zero wood, **when** the scene renders, **then** no wood bundle is shown; **given** the hero carries one or more pieces, **then** a visible bundle reflects the carried wood up to the carry limit, updating on pickup and stoke without changing any gather/carry rule.
4. **Given** the hero holds the lantern, **when** the scene renders, **then** the lantern body and warm core glow are visible from gameplay and close-up views, and the lantern's local light remains visibly subordinate to the lit campfire at all times.
5. **Given** the same world seed, tick, and input sequence, **when** two captures are compared, **then** hero geometry, pose, lantern glow, and carried bundle presentation are identical.
6. **Given** any gameplay session, **when** hero visuals change, **then** movement, collision, carry rules, fuel, enemy interactions, controls, EGM layouts, saves, and telemetry remain unchanged.

---

### User Story 2 - Stage 1: Enemies read as rock-golem shadows with ember eyes (Priority: P1)

As a player, I want each shadow enemy to read as a faceted rock-golem creature with chunky stone armor and glowing ember eyes, so threats are recognizable and atmospheric while staying readable in darkness and preserving existing enemy behavior.

**Why this priority**: Enemies are the second half of the user-requested first stage. They must sell the forest-threat fantasy alongside the hero before the campfire, lighting, and environment pass begins.

**Independent Test**: Capture a close-up turnaround of one enemy and a gameplay scene with multiple enemies inside and outside firelight. Verify faceted stone torso/head/limbs, asymmetric rock plates, two ember eyes facing the player, and readable silhouettes in near-darkness. Verify destroyed enemies leave no body or eye glow and host tests confirm enemy behavior is unchanged.

**Acceptance Scenarios**:

1. **Given** a live enemy, **when** it is viewed up close from front, 3/4, side, and back, **then** it reads as a rock-golem built from distinct faceted stone masses — head, torso, shoulders, arms, and legs — rather than a simple stacked box.
2. **Given** an enemy is outside the campfire light, **when** it is alive on screen, **then** its dark faceted silhouette remains discernible and its two ember eyes remain visible regardless of light radius.
3. **Given** multiple enemies are alive, **when** the scene renders, **then** each has a deterministic presentation variation derived from its slot/identity while still reading as the same enemy species and facing toward the player.
4. **Given** an enemy is destroyed, **when** the next frame renders, **then** its body, rock plates, and ember-eye glow disappear with no stale fragments.
5. **Given** any mode or enemy count, **when** enemy visuals change, **then** spawn positions, counts, grid movement, junction targeting, contact, harassment drain, flashlight/light interactions, and enemy determinism remain unchanged.
6. **Given** the same world seed and input sequence, **when** two captures are compared, **then** enemy silhouettes, variation, and eye glows are identical.

---

### User Story 3 - Stage 2: Hero campfire and forest clearing carry the reference composition (Priority: P2)

As a player, I want the campfire to look like a ring of faceted stones and chunky logs with an angular multi-layer flame, embers, and smoke, framed by a dense dark pine forest with boulders, fallen logs, and grass, so the clearing looks like the reference diorama instead of a sparse arena.

**Why this priority**: The campfire and forest environment carry most of the reference mood, but the user explicitly placed them in the second stage after hero and enemy upgrades.

**Independent Test**: Capture the mode-select diorama and gameplay chase view. Verify faceted stone ring, crossed logs, angular layered flames, embers, smoke/glow, pines around the clearing perimeter, boulders, fallen logs, and grass tufts, with the playable center open. Verify same-seed layout stability and unchanged gameplay via host tests.

**Acceptance Scenarios**:

1. **Given** the campfire is visible, **when** the scene renders, **then** it shows an irregular ring of faceted stone boulders, thick crossed logs with visible bark/end character, a multi-layer angular flame, rising embers, subtle smoke, and a warm glow halo.
2. **Given** campfire fuel changes, **when** the fuel-driven light radius/intensity shrinks or grows, **then** the visible firelight pool, flame presence, glow, and embers respond while the campfire remains the brightest visual anchor whenever lit.
3. **Given** the 60×60 clearing, **when** the scene renders, **then** dark faceted pine trees form a dense perimeter on all sides, accompanied by faceted boulders, fallen logs, and grass tufts, while the ground near the campfire and gameplay lanes remain open and readable.
4. **Given** two runs with the same world seed, **when** the scene is rendered, **then** campfire and environment presentation are identical; **given** a different seed, **then** decorative variation changes deterministically without affecting gameplay.
5. **Given** decoration or campfire geometry, **when** gameplay runs, **then** none of it affects collision, prop spawning, enemy spawning, fuel, scoring, controls, or core RNG.
6. **Given** boot/mode-select, **when** no hero or enemies are present, **then** the campfire and forest perimeter still form a complete attractive backdrop behind the menu UI.

---

### User Story 4 - Stage 2: Lighting and atmosphere sell warm firelight against cold night (Priority: P2)

As a player, I want warm firelight and the player lantern to carve readable pools out of deep blue-black forest darkness, with fog, vignette, embers, smoke, and subtle facet highlights, so every screen matches the reference atmosphere without hurting playability or frame pacing.

**Why this priority**: Lighting and atmosphere are the final glue of the user-requested second stage. They complete the reference mood after the campfire and environment geometry exist.

**Independent Test**: Capture gameplay, mode-select, paused, and game-over frames with the campfire at high, medium, and near-zero fuel. Verify a warm orange/amber center, cool blue-black shadows and distance falloff, readable hero/enemies, player lantern dimmer than the campfire, and stable frozen pause/game-over frames. Verify deterministic captures and the 60 Hz target.

**Acceptance Scenarios**:

1. **Given** an active session at normal fuel, **when** the scene renders, **then** the ground and nearby objects show a warm orange/amber firelight pool, surrounding objects/trees fall into deep cool blue-black values, and faceted surfaces show enough highlight/shadow separation to read their planes.
2. **Given** the player is away from the campfire, **when** the lantern is on, **then** it lights a small warm local pool around the hero and remains strictly dimmer than the lit campfire; **given** the menu has no player, **then** the lantern contributes no light.
3. **Given** fog, vignette, smoke, embers, and glow effects, **when** the scene renders, **then** they deepen the night-forest mood without obscuring the HUD, nearby pickups, the hero, or active enemies.
4. **Given** campfire fuel reaches zero or near-zero, **when** the scene renders, **then** the fire and its glow dim gracefully while remaining visually coherent with the game-over state and never making the lantern brighter than a lit campfire.
5. **Given** paused or game-over screens, **when** displayed, **then** the atmosphere remains visually consistent and frozen with the scene; menu orbit and UI remain readable.
6. **Given** a 60-second session with maximum supported enemies, props, sparks, and environment dressing, **when** rendered on the target display, **then** the experience holds the 60 Hz target with no sustained frame drops, and repeated seed/input captures are identical.

---

### Edge Cases

- What happens when the hero has zero carried wood or reaches the carry limit? The visual bundle must hide when empty, grow to a bounded maximum at carry limit, and never reveal extra gameplay state.
- What happens when the hero picks up wood, stokes the fire, pauses, restarts, or changes mode? The carried bundle and all hero presentation must reset or update with the existing core state without leaking across sessions.
- What happens when an enemy is destroyed, respawned by a new session, or rendered outside light radius? Its body/eyes must disappear cleanly on destruction, reappear only on valid new spawns, and stay readable in darkness while alive.
- What happens when the player and enemies overlap or enemies bunch together? Individual silhouettes and ember eyes must remain distinguishable; eye glow must not overwhelm HUD or the fire.
- What happens when campfire fuel is high, low, or zero? Presentation must scale with the existing fuel-driven light; near-zero fire remains coherent and does not mislead gameplay.
- What happens when decoration would sit on the campfire, gameplay props, enemy lanes, or the open clearing center? Decoration must be excluded, subdued, or placed outside gameplay-critical space so pickups and threats stay readable.
- What happens when the camera is close to trees, rocks, or the hero lantern? Geometry and glow must not clip through the camera or fill the screen with additive wash.
- What happens on boot/mode-select, pause, and game-over with no hero/enemy input? The diorama must render completely and deterministically; lantern is off when no player exists and frozen scenes do not animate.
- What happens when a visual resource or enhanced model is unavailable? The existing flat/primitive fallback path must keep the game playable without crash or garbage rendering.
- What happens on different TV gamma/contrast settings? The warm center, cold edges, hero/enemy silhouettes, and HUD must remain legible after tuning on Dolphin/real Wii.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-064**: The visual upgrade MUST be delivered in two ordered stages: **Stage 1** covers the hero and enemy appearance; **Stage 2** covers the campfire, lighting, and environment atmosphere. Stage 1 MUST be independently reviewable and accepted before Stage 2 is accepted.
- **FR-065**: The hero MUST be presented as an original, chunky, faceted low-poly woodsman recognizable by a cap, layered orange parka/collar, olive trousers with knee/boot read, backpack with rolled bedroll, hand lantern, and carried wood bundle, replacing the plain box-stack silhouette.
- **FR-066**: Hero facing MUST remain obvious from front, 3/4, side, and back views in the gameplay chase camera through silhouette, lantern, backpack, and carried-bundle placement.
- **FR-067**: The hero's visible carried wood bundle MUST reflect zero through the existing carry limit based only on read-only carried-wood state, updating on pickup/stoke/restart without changing gather, carry, stoke, or fuel rules.
- **FR-068**: The hero's hand lantern MUST show a visible lantern body and warm additive core glow, and its local light MUST remain visibly subordinate to the lit campfire at all times; the menu with no player MUST show no player lantern light.
- **FR-069**: Every alive enemy MUST be presented as an original faceted rock-golem creature with distinct stone head, torso, shoulder/arm, and leg masses plus two glowing ember eyes, replacing the plain two-box silhouette.
- **FR-070**: Every alive enemy MUST remain drawn as a readable dark faceted silhouette with visible ember eyes regardless of light radius; destroyed enemy slots MUST leave no body or glow. Enemy presentation variation MUST be deterministic per enemy identity/slot and must not affect behavior.
- **FR-071**: Stage 2's campfire MUST show an irregular faceted stone ring, chunky crossed logs, a multi-layer angular flame, rising embers, subtle smoke, and a warm halo; it MUST remain the brightest visual anchor whenever lit and MUST follow the existing core fuel-driven light radius/intensity without writing core values.
- **FR-072**: Stage 2's environment MUST add a dense dark faceted pine perimeter around the clearing plus faceted boulders, fallen logs, and grass tufts, keeping the campfire center and gameplay lanes open; decoration MUST be deterministic from world seed and MUST NOT affect collision, spawns, fuel, scoring, controls, or core RNG.
- **FR-073**: Stage 2's lighting and atmosphere MUST strengthen warm firelight versus cool blue-black night, add deeper shadows/edge falloff, facet highlight separation, distance fog/darkening, vignette, smoke, embers, and glow effects, and keep the hero, pickups, enemies, and HUD readable across gameplay, mode-select, pause, and game-over screens.
- **FR-074**: All upgraded visual presentation MUST be deterministic and tick-derived: no wall-clock reads, no core RNG consumption, no writes to persistent or per-tick gameplay state, and identical seed/input sequences MUST produce identical presentation frames.
- **FR-075**: The art upgrade MUST preserve all existing gameplay, balance, modes, flow, persistence, controls, EGM struct layouts, host tests, and boundary guards unchanged; platform code MUST remain free of heap allocation and read core state only.
- **FR-076**: The experience MUST hold the existing 60 Hz simulation/render target with maximum supported enemies, props, sparks, and environment dressing, and MUST degrade gracefully to the existing playable fallback if enhanced visuals/resources are unavailable.
- **FR-077**: All new meshes, textures, and visual assets MUST be original or clearly licensed (for example CC0/OFL) with provenance recorded; no reference-image or unlicensed third-party artwork may be copied into the game.
- **FR-078**: Acceptance MUST include deterministic visual captures for Stage 1 (hero front/3/4/side/back and enemy turnaround plus gameplay) and Stage 2 (campfire close-up, gameplay chase, mode select, pause, game over), plus host and boundary regression runs proving no gameplay changes.

### Key Entities

- **Hero visual**: Stage 1 character presentation — cap, parka, trousers/boots, backpack/bedroll, lantern with glow, and carried wood bundle; derived from read-only player/carry state and animation tick, never gameplay state.
- **Rock-golem enemy visual**: Stage 1 enemy presentation — faceted stone body regions, deterministic variation, and ember eyes; derived from read-only enemy identity/position/liveness and tick.
- **Campfire visual**: Stage 2 hero prop — faceted stone ring, crossed logs, angular layered flame, embers, smoke, and halo; follows read-only fuel-derived light.
- **Forest environment dressing**: Stage 2 deterministic non-gameplay set of pines, boulders, fallen logs, and grass tufts framing the clearing; no collision or gameplay effect.
- **Lighting and atmosphere presentation**: Stage 2 lighting/fog/vignette/glow treatment for firelight, player lantern, darkness, and screen consistency; presentation-only with no core writes.
- **Stage acceptance capture set**: Required deterministic screenshots/frames for Stage 1 and Stage 2 sign-off on Dolphin/real Wii.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-038**: Stage 1 hero visual review passes 100% of the reference checklist from a gameplay camera: cap, orange parka/collar, olive trousers, boots, backpack with bedroll, lantern body/glow, and carried wood bundle (when carrying wood) are all identifiable without HUD labels.
- **SC-039**: Stage 1 enemy visual review passes 100% of the reference checklist: faceted stone head/torso/shoulders/arms/legs, two ember eyes facing the player, readable silhouette in darkness, and zero visible remnants for destroyed enemies.
- **SC-040**: Stage 1 is independently demonstrated and accepted (hero and enemy captures plus regression checks) before Stage 2 is accepted; Stage 2 does not become a prerequisite for Stage 1 value.
- **SC-041**: Stage 2 campfire visual review shows all required elements — faceted stone ring, crossed logs, angular multi-layer flame, embers, smoke, and warm halo — with the campfire brightest when lit and responsive to fuel changes in captures.
- **SC-042**: Stage 2 gameplay and mode-select captures show all required environment categories — pine forest perimeter, boulders, fallen logs, and grass tufts — framing an unobstructed playable center; same-seed captures match while different seeds vary deterministically.
- **SC-043**: Stage 2 atmosphere captures show a warm orange/amber firelit center, deep cool blue-black shadows/distance falloff, visible smoke/embers/glow, and a hero lantern that is visibly dimmer than the campfire in all lit frames.
- **SC-044**: All existing host tests, boundary guards, and EGM layout pins pass unchanged, with zero gameplay telemetry drift attributable to this feature; repeated captures for identical seed/input are identical.
- **SC-045**: A 60-second maximum-entity session maintains the 60 Hz target on Dolphin/real Wii without sustained frame drops, and the fallback path remains playable without crashes or garbage rendering.
- **SC-046**: Asset provenance is 100% documented for new meshes/textures, with no copied reference-repo or unlicensed artwork present.

## Assumptions

- The six images in `assets/inspirations/` are aesthetic direction only: they are not shipped as game assets, and all models/textures will be created originally in the project or sourced under a clear license with credits.
- This feature builds on the existing M7 visual identity pass rather than replacing its palette, UI skin, camera, audio, or gameplay systems; only the specified hero, enemy, campfire, lighting, and environment presentation are upgraded.
- The user explicitly ordered the delivery: Stage 1 hero and enemy first; Stage 2 campfire, lighting, and environment atmosphere after Stage 1. Within Stage 2, campfire/environment and lighting/atmosphere may be developed incrementally but are accepted together as the second stage.
- The target is a strong stylized approximation (roughly 80–85% of the reference mood) within fixed-function Wii constraints, not photo-identical concept art; true soft shadows, ambient occlusion, volumetric smoke, bloom, and depth-of-field are not required and may be approximated with palette, fog, vertex/facet shading, additive/alpha overlays, and glow.
- The floating-island diorama edge shown in one reference image is optional inspiration; the playable 60×60 clearing and forest-perimeter framing remain the shipped scene.
- The campfire's fuel-driven radius/intensity and the player lantern's existing lighting rule remain read-only presentation inputs; no new gameplay-affecting light sources are added.
- Existing M6/M7 scene fallback behavior remains available when enhanced visual resources are unavailable.
- Performance acceptance is measured with the existing deterministic capture path and Dolphin/target Wii checks at the standard Wii display mode; 16:9-specific layout changes are out of scope.
- No new audio, UI redesign, gameplay rule, save format, or core state is required by this feature.
