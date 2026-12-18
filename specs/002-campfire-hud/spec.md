# Feature Specification: M2 — Campfire & HUD

**Feature Branch**: `002-campfire-hud`

**Created**: 2026-12-18

**Status**: Draft

**Input**: User description: "Milestone 2 Campfire & HUD: campfire fuel decay with difficulty scaling, dynamic lighting via GX_LIGHT0 scaled by fuel, and HUD overlay with fuel readout, session timer, and best time"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Fuel decay simulation (Priority: P1)

As a developer, I want the campfire fuel to drain continuously at a difficulty-scaled rate inside the deterministic core, so that the survival pressure of the game is verifiable on the host without hardware.

**Why this priority**: Fuel decay is the game's central pressure mechanic and the first consumer of `ElephantState.campfire_fuel`; every lighting, threat, and stoke behavior depends on it. Constitution Principle III (deterministic 60 Hz sim) applies directly.

**Independent Test**: A host test advances the core N ticks from a known `BalanceConfig` and asserts `campfire_fuel` follows the PRD formula exactly, clamped to `[0, 100]`.

**Acceptance Scenarios**:

1. **Given** a session start with `campfire_fuel = 100.0f`, **when** 600 ticks (10 s) elapse, **then** fuel equals `100.0f - integral(base_drain + session_time_sec * difficulty_factor)` from the `BalanceConfig`, matching the host reference within float tolerance.
2. **Given** fuel near zero, **when** ticks continue past depletion, **then** fuel clamps at `0.0f` and never goes negative.
3. **Given** two core instances with identical seeds and tick counts, **when** compared, **then** fuel values are bit-identical (determinism).

### User Story 2 - Dynamic lighting from fuel (Priority: P2)

As a player, I want the campfire's point light to shrink and dim as fuel drains, so that I can feel the fire dying and read the danger level from the world itself.

**Why this priority**: Visualizes the P1 simulation on target hardware; proves the core→platform data path (core computes fuel, platform maps it to `GX_LIGHT0`) before more lighting is added in M4.

**Independent Test**: On Wii/Dolphin, run a session with a fast-drain `BalanceConfig` override and observe the light radius and intensity decreasing linearly with the fuel value.

**Acceptance Scenarios**:

1. **Given** `campfire_fuel = 100.0f`, **when** the scene renders, **then** `GX_LIGHT0` uses the maximum radius and intensity defined by the platform lighting table.
2. **Given** fuel at 50%, **when** the scene renders, **then** light radius and intensity are linearly interpolated (50% of the max range), verifiable on-screen in Dolphin.
3. **Given** fuel at 0, **when** the scene renders, **then** the campfire light is extinguished (zero intensity) and the scene is lit only by ambient minimum.

### User Story 3 - HUD overlay (Priority: P1)

As a player, I want a persistent HUD showing fuel as `NN / 100`, the session timer, and the best time, so that I always know my survival pressure and record without leaving the action.

**Why this priority**: The HUD is the player's only feedback channel in M2 (no enemies yet); it is pure read-only rendering of `ElephantState` and must exist before lighting gameplay can be judged.

**Independent Test**: Launch on Wii/Dolphin and verify the HUD strings update live: fuel ticks down, timer counts up in `MM:SS`, and best time displays `Best: MM:SS` (or a placeholder when no record exists).

**Acceptance Scenarios**:

1. **Given** a running session, **when** the HUD renders, **then** it shows the fuel readout formatted exactly as `NN / 100` (integer percent of `campfire_fuel`), updated every frame.
2. **Given** a running session, **when** the HUD renders, **then** the session timer shows elapsed time as `MM:SS` derived from `session_time_sec`, and the record line shows `Best: MM:SS` from `best_time_sec`.
3. **Given** no prior record (`best_time_sec` unset), **when** the HUD renders, **then** the record line shows a defined placeholder (e.g., `Best: --:--`) without crashing.
4. **Given** the HUD, **when** inspected in code, **then** it is a read-only consumer of `ElephantState`/`GoldfishContext` in the platform layer; no game logic runs inside HUD drawing code.

## Edge Cases

- What happens when `best_time_sec` is 0 (fresh install)? The HUD shows the defined placeholder, not `00:00`, unless the plan explicitly chooses otherwise.
- What happens when fuel drains to exactly 0 mid-frame? Lighting and HUD both reflect 0 in the same tick; no one-frame flicker between values.
- What happens if the session runs longer than 99:59? Timer formatting stays well-defined (e.g., clamps or rolls to `100:00`); the plan picks one and the host test pins it.
- What happens on a display without GRRLIB font support for the slash character? Fallback formatting is defined so the HUD never shows garbage.
- What happens to lighting when fuel is restored by a future stoke (M3)? The mapping is a pure function of current fuel, so relighting works with no extra state.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-008**: The core MUST decay `campfire_fuel` every tick using `base_drain + session_time_sec * difficulty_factor` from `BalanceConfig`, integrating over the fixed 60 Hz step.
- **FR-009**: `campfire_fuel` MUST be clamped to the range `[0.0f, 100.0f]` at all times; negative fuel MUST NOT be representable after any update.
- **FR-010**: `session_time_sec` MUST increment by exactly 1/60 per tick while a session is active, and MUST reset at session start.
- **FR-011**: The platform layer MUST map `campfire_fuel` linearly to `GX_LIGHT0` point-light radius and intensity at the campfire position `(0, 0, 0)`, with zero fuel producing zero intensity.
- **FR-012**: The HUD MUST render, every frame: fuel as `NN / 100`, session timer as `MM:SS`, and the record line as `Best: MM:SS` with a defined placeholder when no record exists.
- **FR-013**: All decay, timer, and lighting-mapping computations MUST live in `src/core/` as pure functions of explicit inputs; the platform layer MUST only read computed values.
- **FR-014**: The M2 host test suite MUST cover fuel decay formula, clamping at 0 and 100, timer accumulation over 3,600 ticks, and lighting-mapping endpoints, all passing under native clang.

## Key Entities

- **campfire_fuel**: `ElephantState` field, float in `[0, 100]`, drains per tick, sole driver of lighting intensity.
- **session_time_sec**: `ElephantState` field, elapsed seconds since session start; both the difficulty scaler input and the timer display source.
- **best_time_sec**: `ElephantState` field, the record; read-only in M2 (written in M5).
- **BalanceConfig entries**: `base_drain`, `difficulty_factor`, and the lighting radius/intensity endpoints — all tunables, no literals in logic.
- **HUD view**: Platform-layer read-only overlay consuming core-computed values.

## Success Criteria *(mandatory)*

- **SC-005**: With default `BalanceConfig`, a no-input session survives exactly the number of ticks predicted by the host reference model (±1 tick) before fuel reaches 0.
- **SC-006**: Fuel decay is deterministic: two runs with identical seeds produce bit-identical fuel series over 60 seconds.
- **SC-007**: On Wii/Dolphin, the HUD updates every frame with no visible stutter, and light radius/intensity visibly track the fuel bar across a full drain.
- **SC-008**: The M2 host test suite runs green in under 10 seconds and covers every FR-008…FR-014 behavior with at least one assertion each.

## Assumptions

- The fuel formula is integrated per tick as `fuel -= (base_drain + session_time_sec * difficulty_factor) * (1/60)`; the plan may refine discretization but must pin one rule with a host test.
- "Session start" begins when the player gains control in M2's minimal loop; menu/reset flow is defined in the plan.
- Best-time recording UI is display-only in M2; persistence arrives in M5.
- GRRLIB 2D drawing is used for the HUD; exact font and screen positions are plan-level details.
- Enemies, wood gathering, audio, and save data are out of scope; fuel loss in M2 comes only from natural decay.
- This spec conforms to Constitution v1.0.0: EGM separation (Principle I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).