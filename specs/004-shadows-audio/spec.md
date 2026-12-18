# Feature Specification: M4 — Shadows & Audio

**Feature Branch**: `004-shadows-audio`

**Created**: 2026-12-18

**Status**: Draft

**Input**: User description: "Milestone 4 Shadows & Audio: enemy threat that closes in when the light is low, flashlight repulsion mechanic, shadow rendering, and audio via aesndlib (fire crackle, enemy cues, stoke feedback)"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Enemy threat scaled by fuel (Priority: P1)

As a player, I want enemies to approach the campfire faster when the light is weak, so that low fuel translates directly into tangible danger and stoking wood becomes an act of defense.

**Why this priority**: Enemies are the payoff of the M2/M3 fuel economy — the first reason to gather wood beyond the HUD number. Constitution Principles I and III: enemy positions and approach logic are deterministic core state driven purely by fuel and seed.

**Independent Test**: A host test spawns enemies from `world_seed`, advances ticks with scripted fuel values, and asserts approach speed and threat pressure scale monotonically with decreasing fuel.

**Acceptance Scenarios**:

1. **Given** a session with `world_seed`, **when** the tick loop starts, **then** enemies spawn at deterministic positions outside the light radius, from the seeded scatter function.
2. **Given** fuel at 100, **when** ticks elapse, **then** enemies stay beyond the light boundary or approach at the minimum defined rate.
3. **Given** fuel draining toward 0, **when** ticks continue, **then** enemy approach rate increases monotonically; with fuel at 0, enemies reach the campfire boundary within the PRD-defined worst-case time.
4. **Given** fuel restored by a stoke, **when** the light radius grows, **then** enemies inside the new radius are repelled or destroyed per the `BalanceConfig` rule, deterministically.

### User Story 2 - Flashlight repulsion (Priority: P2)

As a player, I want to aim a flashlight that pushes enemies back within its cone, so that I have an active, aiming-based defense on top of fuel management.

**Why this priority**: Adds player skill on top of the economy loop; must be testable on the host as a pure cone-vs-position check before hardware polish.

**Independent Test**: A host test places enemies in and out of the flashlight cone and asserts repulsion is applied only to enemies inside the cone, with force/range from `BalanceConfig`.

**Acceptance Scenarios**:

1. **Given** an enemy inside the flashlight cone, **when** the flashlight is active, **then** the enemy's approach is reversed or slowed per the `BalanceConfig` repulsion rule.
2. **Given** an enemy outside the cone, **when** the flashlight is active, **then** the enemy is unaffected.
3. **Given** the flashlight aimed at the campfire side of an enemy, **when** ticks advance, **then** repulsion is a pure function of cone geometry and enemy position — no hidden state.

### User Story 3 - Shadow rendering (Priority: P3)

As a player, I want enemies rendered as dark shapes that emerge from the darkness and recede into the light, so that the threat is readable at a glance.

**Why this priority**: Visual communication of the P1 threat; shadow silhouette style keeps the low-poly target budget. Rendering is platform-layer only; it consumes core-computed enemy state.

**Independent Test**: On Wii/Dolphin, run a session and verify enemies are visible as dark silhouettes whose visibility correlates with light radius, and that rendering never mutates core state.

**Acceptance Scenarios**:

1. **Given** enemies within the camera frustum, **when** the scene renders, **then** they appear as low-poly dark shapes consistent with the shadow aesthetic.
2. **Given** enemies beyond the light radius, **when** the scene renders, **then** they are rendered (silhouetted) rather than culled, so the player can hear/see approaching threat.
3. **Given** the render pass, **when** inspected in code, **then** it reads only from computed core state; no game logic executes in rendering code.

### User Story 4 - Audio via aesndlib (Priority: P2)

As a player, I want audio feedback — fire crackle scaled by fuel, enemy proximity cues, and stoke sounds — so that danger is perceptible without looking at the HUD.

**Why this priority**: Audio is the accessibility and tension channel for the threat loop; it is hardware I/O that must stay isolated per Constitution Principle IV.

**Independent Test**: On Wii/Dolphin, verify fire loop volume tracks fuel, enemy cues trigger on approach thresholds, and stoke plays a sound; a host test verifies the audio *event* emission (which cue, when) is core-computed.

**Acceptance Scenarios**:

1. **Given** a running session, **when** fuel drops below thresholds from `BalanceConfig`, **then** enemy proximity cues increase in frequency/intensity accordingly.
2. **Given** a stoke, **when** the event fires, **then** the platform layer plays the stoke sound; the audio trigger is emitted as a core event, not hardcoded in the audio driver.
3. **Given** fuel at 0, **when** the scene runs, **then** the fire crackle fades out and enemy cues dominate, with all `aesndlib` calls confined to `src/platform/`.

## Edge Cases

- What happens when enemies reach the campfire at fuel 0? The session-end condition fires (defined in the plan); enemies stop updating afterward, deterministically.
- What happens when a stoke repels enemies while the flashlight also affects them? Repulsion sources compose by one pinned rule (e.g., max effect wins); the host test pins it.
- What happens when enemy count exceeds the visible-entity cap? Spawning stops at capacity; `MAX_VISIBLE` is never overflowed.
- What happens if the flashlight is aimed at 0 fuel (darkness)? Repulsion still works as a pure cone check; audio/shadow rules remain independent of light.
- What happens on hardware with audio disabled or init failure? The game degrades gracefully — no crash, silent play — per the graceful-degradation rule.
- What happens to enemy state across sessions? Enemies are per-session transient state; only `world_seed` and `best_time_sec` persist.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-022**: The core MUST spawn enemies deterministically from `world_seed` at positions outside the light radius, with count and spawn band from `BalanceConfig`.
- **FR-023**: Enemy approach rate MUST be a deterministic function of `campfire_fuel`, monotonically increasing as fuel decreases, with endpoints from `BalanceConfig`.
- **FR-024**: The core MUST implement flashlight repulsion as a pure cone-geometry check: enemies inside the active cone are repelled per the `BalanceConfig` rule; enemies outside are unaffected.
- **FR-025**: The core MUST emit audio *events* (cue type, intensity, trigger tick) as data; `aesndlib` playback MUST live entirely in `src/platform/` and consume those events read-only.
- **FR-026**: Enemy rendering (shadow silhouettes) MUST be platform-layer only, reading computed core state; no game logic in render code.
- **FR-027**: All enemy, flashlight, and event-emission logic MUST be pure functions in `src/core/`, host-testable with native clang.
- **FR-028**: The M4 host test suite MUST cover seeded spawn determinism, monotonic approach scaling, cone repulsion boundaries, repulsion composition rules, and audio-event emission ordering, all passing.

## Key Entities

- **enemy state**: Per-session core state — position, approach rate, alive flag; driven purely by fuel, seed, and flashlight.
- **flashlight cone**: Player-aimed cone (direction, range from `BalanceConfig`); the repulsion source.
- **audio events**: Core-emitted cue records (type, intensity, tick); the boundary data between core and `aesndlib`.
- **light radius**: Derived from `campfire_fuel` (M2 mapping); gates spawn band, repulsion, and shadow visibility.
- **BalanceConfig entries**: enemy count, approach endpoints, flashlight range/force, audio thresholds.

## Success Criteria *(mandatory)*

- **SC-013**: A no-input session at fuel 0 ends with enemies reaching the campfire within the PRD worst-case time; a well-stoked session delays this indefinitely (host-measured).
- **SC-014**: Enemy simulation is deterministic: identical seed + fuel series produce bit-identical enemy positions over 60 seconds.
- **SC-015**: On Wii/Dolphin, threat is perceptible without the HUD: audio cues and silhouettes communicate fuel state across a full drain.
- **SC-016**: The M4 host test suite runs green in under 10 seconds and covers every FR-022…FR-028 behavior with at least one assertion each.

## Assumptions

- "Shadow" enemies are dark low-poly silhouettes; no dynamic shadow mapping is required beyond the aesthetic.
- Flashlight aiming uses the nunchuk/analog stick per the PRD controls section; exact mapping is plan-level.
- Audio assets (crackle, cue, stoke) are simple generated or small samples; asset pipeline is plan-level.
- Session-end condition when enemies reach the fire is defined in the plan; M4 may end the session on contact.
- Persistence and deadzone tuning are out of scope (M5); fuel sources remain decay and stoke.
- This spec conforms to Constitution v1.0.0: EGM separation (Principle I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).