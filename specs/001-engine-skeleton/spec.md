# Feature Specification: M1 — Engine Skeleton

**Feature Branch**: `001-engine-skeleton`

**Created**: 2026-12-18

**Status**: Draft

**Input**: User description: "Milestone 1 Engine Skeleton: devkitPro toolchain build, EGM state structs (ElephantState/GoldfishContext), native host test harness, and player cube rendered on Wii via GRRLIB"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Native host build & test harness (Priority: P1)

As a developer, I want the entire core simulation to compile and run natively on macOS under `clang` with a unit-test harness, so that I can verify game logic in seconds without a Wii or emulator.

**Why this priority**: Every later milestone depends on fast, hardware-free verification. This makes Constitution Principle II (host-testable core boundary) concrete; without it, iteration requires full cross-compilation and hardware deploys.

**Independent Test**: From a clean checkout, the host test target compiles `src/core/*` plus the test suite with native clang and exits 0 — no Wii, no devkitPPC required.

**Acceptance Scenarios**:

1. **Given** a clean checkout with Xcode command line tools, **when** the host test target is invoked, **then** every file under `src/core/` compiles cleanly and the test binary exits with code 0.
2. **Given** a core source file that includes `ogc.h`, `gccore.h`, `wiiuse/wpad.h`, or `grrlib.h`, **when** the host build runs, **then** compilation fails, enforcing the core/platform boundary at build time.
3. **Given** the harness with a trivial deterministic function (e.g., fuel clamped to [0,100]), **when** the harness runs, **then** all assertions pass and the harness reports the number of tests executed.

### User Story 2 - EGM state structs (Priority: P1)

As a developer, I want the `ElephantState` and `GoldfishContext` structs defined with their PRD-mandated fields, so that all persistent world state and per-frame transient state are strictly separated from day one.

**Why this priority**: The Elephant-Goldfish Model is Constitution Principle I; every milestone's logic attaches to these structs. Defining them now prevents retrofitting state ownership later.

**Independent Test**: A host test instantiates both structs, mutates `ElephantState` only through its pure update functions, and verifies `GoldfishContext` fields reset or are re-initialized between ticks.

**Acceptance Scenarios**:

1. **Given** a freshly zeroed `ElephantState`, **when** inspected, **then** it contains `world_seed`, `best_time_sec`, `session_time_sec`, `campfire_fuel`, `static_props[MAX_PROPS]`, and a `BalanceConfig`, matching the PRD field list.
2. **Given** a `GoldfishContext`, **when** the harness simulates 64 ticks, **then** it provides `input_history[32]`, `sparks[MAX_PARTICLES]` ring pool, `visible_entity_ids[MAX_VISIBLE]`, and `FrameTelemetry`, and none of its fields are written to persistent storage.
3. **Given** two `ElephantState` instances advanced with identical seeds and inputs, **when** compared field by field, **then** every field is bit-identical (determinism).

### User Story 3 - Player cube on Wii via GRRLIB (Priority: P2)

As a player, I want to see a player cube move across a dark 3D scene on Wii hardware or Dolphin, controlled by the Nunchuk stick and aiming with the IR pointer, so that the game world and basic controls are verified end-to-end on target hardware.

**Why this priority**: Proves the toolchain, GRRLIB 3D mode, and WPAD input path work before any gameplay logic is layered on. Not P1 because all logic work can proceed on the host harness without hardware.

**Independent Test**: Launch the `.dol` on Dolphin: a lit low-poly ground plane renders, the cube moves in the XZ plane with the Nunchuk stick, and stops when the stick is within the 0.15 deadzone.

**Acceptance Scenarios**:

1. **Given** the built `.dol`, **when** launched on Wii or Dolphin, **then** a 60x60 ground plane and a player cube render at ~60 fps with no crash.
2. **Given** the Nunchuk stick fully deflected, **when** input is sampled, **then** the cube moves in the XZ plane (no vertical axis) and position updates come from the deterministic core tick, not the platform layer.
3. **Given** the stick within the 0.15 deadzone, **when** input is sampled, **then** movement is zero; **Given** the IR pointer active, **when** sampled, **then** aim direction is projected onto the ground plane.

## Edge Cases

- What happens when the host compiler is older than C11/C++17 support? The build must fail with a clear diagnostic, not silently degrade.
- What happens on Wii when no Nunchuk is attached? The game boots and runs at tick rate with zeroed analog input; no crash, no hang in the input poll.
- What happens when `world_seed` is 0 or `UINT32_MAX`? Both are valid seeds and must produce distinct, stable layouts.
- What happens if a tick takes longer than 1/60 s? The tick loop clamps catch-up work (no spiral of death) and records overrun in `FrameTelemetry`.
- What happens to `GoldfishContext` between sessions? It is re-initialized; no residue from the previous run is observable.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The project MUST build with the devkitPro/`devkitPPC` toolchain via a Makefile producing a `.dol` that runs on Wii hardware and in Dolphin.
- **FR-002**: The project MUST provide a host test target that compiles `src/core/*` plus the test suite with native macOS `clang` and requires no Wii or devkitPPC.
- **FR-003**: Files under `src/core/` MUST NOT include `ogc`/`gccore.h`, `wiiuse/wpad.h`, or `grrlib.h`; the host build MUST fail if this boundary is violated.
- **FR-004**: `ElephantState` fields MUST be mutated only via pure deterministic functions that take explicit inputs and return or mutate a provided state instance; the struct MUST contain `world_seed`, `best_time_sec`, `session_time_sec`, `campfire_fuel`, `static_props[MAX_PROPS]`, and `BalanceConfig`.
- **FR-005**: `GoldfishContext` MUST provide `input_history[32]`, `sparks[MAX_PARTICLES]`, `visible_entity_ids[MAX_VISIBLE]`, and `FrameTelemetry`, and MUST NOT persist any data across sessions.
- **FR-006**: The simulation MUST advance on a fixed 60 Hz tick driven from the core, with the platform layer only feeding input and consuming render state.
- **FR-007**: Player movement MUST use Nunchuk stick input in the XZ plane with a 0.15 analog deadzone, and IR aim MUST be projected onto the ground plane.

## Key Entities

- **ElephantState**: Long-lived persistent world state (seed, records, fuel, props, balance config); mutated only through pure functions.
- **GoldfishContext**: Per-tick transient context (input ring buffer, spark pool, visible IDs, telemetry); never persisted.
- **BalanceConfig**: Tunable numeric parameters referenced by name (drain rates, carry limit, stoke amounts, deadzone) so no magic numbers live in logic code.
- **Core/Platform boundary**: `src/core/` (host-testable, no hardware headers) vs `src/platform/` (Wii I/O: GX/GRRLIB, WPAD, libfat).
- **Test harness**: Native host executable that runs deterministic assertions over core functions.

## Success Criteria *(mandatory)*

- **SC-001**: Host test target compiles and exits 0 in under 10 seconds from a clean checkout, with zero hardware dependencies.
- **SC-002**: 100% of files in `src/core/` compile under native clang with no hardware headers (verified by build, not review).
- **SC-003**: Two core simulations with identical seeds and inputs produce bit-identical state after 3,600 ticks (60 s).
- **SC-004**: On Wii/Dolphin the scene renders stably at 60 fps for a 60-second session with no crash, and Nunchuk movement responds within one frame.

## Assumptions

- `BalanceConfig` is the single source of tunables; default values will be fixed during planning, not in this spec.
- `MAX_PROPS`, `MAX_PARTICLES`, `MAX_VISIBLE` sizes are engineering choices left to the plan; the spec fixes only their existence in the structs.
- Dolphin is treated as equivalent to hardware for M1 verification; real-console sign-off happens in M5.
- Audio, persistence, lighting gameplay, and enemies are out of scope; M1 delivers build, state, and movement only.
- All five milestones will be spec'd before planning; plan.md/tasks.md are deferred per milestone.
- This spec conforms to Constitution v1.0.0: EGM separation (Principle I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).