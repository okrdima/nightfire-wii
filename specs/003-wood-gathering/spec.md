# Feature Specification: M3 — Wood Gathering

**Feature Branch**: `003-wood-gathering`

**Created**: 2026-12-18

**Status**: Draft

**Input**: User description: "Milestone 3 Wood Gathering: deterministic seeded scattering of wood props on the 60x60 clearing, player carry/stoke loop (carry limit 3, +15 to +30 fuel per stoke), and spark particle feedback"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Seeded wood scattering (Priority: P1)

As a developer, I want wood props scattered deterministically around the campfire from `world_seed` at session start, so that every run with the same seed has the same resource layout and the gathering economy is testable on the host.

**Why this priority**: Wood is the only fuel source; scattering must exist and be deterministic before the carry/stoke loop can be built or tested. Constitution Principles I and III apply: props live in `ElephantState.static_props` and come from a pure seeded function.

**Independent Test**: A host test generates the prop layout for a fixed seed twice and asserts bit-identical `static_props`, then asserts every prop lies within the 60x60 clearing and outside a minimum radius around `(0, 0, 0)`.

**Acceptance Scenarios**:

1. **Given** a `world_seed`, **when** the scatter function runs, **then** `static_props[MAX_PROPS]` is filled with positions inside the 60x60 clearing, none within the campfire exclusion radius, deterministically.
2. **Given** two generations with the same seed, **when** compared, **then** every prop field is bit-identical; **Given** different seeds, **then** layouts differ.
3. **Given** the layout, **when** the host asserts count and spacing rules from `BalanceConfig`, **then** minimum prop count and minimum inter-prop spacing hold.

### User Story 2 - Carry and stoke loop (Priority: P1)

As a player, I want to pick up wood props near the fire (max 3 carried) and stoke the campfire to gain fuel, so that I can actively fight the fuel drain.

**Why this priority**: This is the complete survival loop of M3 — gather, carry, stoke — and the first player-driven mutation of `campfire_fuel`. Constitution Principle I: carry state and prop removal are pure state transitions.

**Independent Test**: A host test drives pickup, carry-limit, and stoke transitions from scripted inputs and asserts prop counts, carried count, and fuel deltas match the PRD rules exactly.

**Acceptance Scenarios**:

1. **Given** an uncollected prop within pickup range, **when** the player inputs the pickup action, **then** the prop is removed from `static_props`, carried count increments, and fuel is unchanged.
2. **Given** 3 props already carried, **when** the player attempts another pickup, **then** the pickup is rejected and the carry count stays at 3.
3. **Given** 1-3 props carried, **when** the player inputs the stoke action near the campfire, **then** fuel increases by `+15` to `+30` (per `BalanceConfig` rule), capped at `100.0f`, and carried props are consumed.
4. **Given** 0 props carried, **when** stoke is attempted, **then** nothing happens and no fuel is gained.

### User Story 3 - Spark particle feedback (Priority: P2)

As a player, I want sparks to burst from the campfire when I stoke wood, so that the fuel gain is felt instantly and visibly.

**Why this priority**: Provides immediate feedback for the stoke action; exercises the `GoldfishContext.sparks` ring pool, proving the EGM split under load. Constitution Principle I: sparks are transient and MUST NOT survive across sessions.

**Independent Test**: A host test performs a stoke and asserts a burst of particles is emitted into `sparks` with lifetimes bounded by `BalanceConfig`; on hardware, the burst is visible in Dolphin.

**Acceptance Scenarios**:

1. **Given** a successful stoke, **when** the tick completes, **then** `sparks` contains a burst whose particle count and lifetime bounds come from `BalanceConfig`.
2. **Given** repeated stokes over time, **when** the ring pool wraps, **then** oldest particles are overwritten without out-of-bounds writes or state leakage.
3. **Given** a fresh session with the same seed, **when** compared to a prior session's `GoldfishContext`, **then** spark state does not carry over (transient-only guarantee).

## Edge Cases

- What happens when a prop is scattered exactly on the pickup-range boundary? Inclusion is defined by one comparison rule pinned by a host test.
- What happens when fuel is at 95 and the player stokes for +30? Fuel clamps at 100.0f; the excess is discarded, not banked.
- What happens if the player drops or switches carry beyond 3 via a bug or exploit? The carry limit is enforced at the state-transition level, not just UI-level.
- What happens when `MAX_PROPS` capacity is exceeded by the scatter function? Generation stops at capacity; the count rule from `BalanceConfig` must never exceed `MAX_PROPS`.
- What happens when sparks are emitted while fuel is at 0 vs 100? The burst rule is a pure function of the stoke event, identical at any fuel level.
- What happens to carried props on session end? They are discarded with the rest of the transient state; only `ElephantState` invariants persist.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-015**: The core MUST generate `static_props` as a pure deterministic function of `world_seed`, filling positions within the 60x60 clearing and outside the campfire exclusion radius.
- **FR-016**: Prop count, minimum spacing, and the campfire exclusion radius MUST come from `BalanceConfig`; no hard-coded literals in generation logic.
- **FR-017**: The core MUST support pickup of the nearest prop within pickup range, incrementing carry count, with a hard cap of 3 carried props enforced in state transitions.
- **FR-018**: The core MUST support stoke: consuming carried props to add `+15` to `+30` fuel (rule from `BalanceConfig`) to `campfire_fuel`, clamped at `100.0f`.
- **FR-019**: Stoke MUST emit a spark burst into `GoldfishContext.sparks` (ring pool), with count and lifetimes from `BalanceConfig`, and MUST NOT write to `ElephantState`.
- **FR-020**: All pickup, carry, stoke, and spark logic MUST be pure functions over explicit state in `src/core/`, host-testable with native clang.
- **FR-021**: The M3 host test suite MUST cover seeded determinism (same seed bit-identical, different seeds differ), carry-limit rejection, stoke clamping at 100, spark ring wrap-around, and transient isolation, all passing.

## Key Entities

- **static_props**: `ElephantState` array of wood props (position, collected flag); the persistent resource layout.
- **world_seed**: `ElephantState` field; sole input to prop scatter, enabling reproducible sessions.
- **carry count**: Transient count of held props (max 3); part of per-session state, reset at session start.
- **sparks**: `GoldfishContext` ring pool of particles; transient visual feedback with bounded lifetimes.
- **BalanceConfig entries**: prop count/spacing, exclusion radius, pickup range, stoke fuel range, spark burst parameters.

## Success Criteria *(mandatory)*

- **SC-009**: Same-seed sessions produce bit-identical prop layouts across 100 host runs; different seeds produce distinct layouts.
- **SC-010**: A scripted host session can survive beyond the natural-drain death point of M2 by gathering and stoking, proving the loop closes.
- **SC-011**: Carry count never exceeds 3 under randomized input fuzzing on the host (10,000 random actions).
- **SC-012**: On Wii/Dolphin, spark bursts render visibly on stoke with no frame-rate regression (still 60 fps target).

## Assumptions

- Pickup is proximity-based (nearest prop within range); no inventory UI or drop mechanic in M3.
- Stoke fuel gain rule (fixed vs. random within +15..+30) is a `BalanceConfig` decision pinned by one host test in the plan.
- Spark visuals use GRRLIB billboards or points in the platform layer; particle simulation data lives in the core.
- Session reset clears carried props and sparks; `world_seed` re-roll policy (fixed vs. new per session) is chosen in the plan.
- Enemies, audio, and persistence are out of scope; fuel sources remain decay (M2) and stoke (M3).
- This spec conforms to Constitution v1.0.0: EGM separation (Principle I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).