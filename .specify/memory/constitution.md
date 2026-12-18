<!--
Sync Impact Report
==================
Version change: 0.0.0 (unfilled template) → 1.0.0 (initial ratification)
                 1.0.0 → 1.0.1 (Next Actions refresh; no principle changes)
Modified sections:
  - [PROJECT_NAME] Constitution → "Night Fire Wii Constitution"
  - Core Principles: all five placeholders replaced with project principles
    (I. Elephant-Goldfish Separation, II. Host-Testable Core Boundary,
    III. Deterministic 60 Hz Simulation, IV. Hardware I/O Isolation,
    V. Milestone-Scoped Delivery)
  - [SECTION_2_NAME] → "Technical Constraints & Standards"
  - [SECTION_3_NAME] → "Development Workflow & Quality Gates"
  - Governance: filled with amendment/versioning rules
  - 1.0.1: Next Actions updated — all five milestone specs now exist under
    specs/001–005; next phase per feature is /speckit-plan then
    /speckit-tasks (previously listed as deferred to /speckit-specify)
Templates requiring updates:
  - .specify/templates/plan-template.md — no change required
  - .specify/templates/spec-template.md — no change required
  - .specify/templates/tasks-template.md — no change required
Deferred items:
  - None. Milestone specs 001–005 are created; planning/implementation
    is tracked per feature.
-->

# Night Fire Wii Constitution

## Core Principles

### I. Elephant-Goldfish Separation (NON-NEGOTIABLE)

The codebase enforces a strict split between long-lived world state and
per-frame transient state:

- **`ElephantState`** (`src/core/elephant_state.h`) holds only persistent
  invariants: `world_seed`, `best_time_sec`, `session_time_sec`,
  `campfire_fuel`, `static_props[MAX_PROPS]`, `BalanceConfig`. It is mutated
  **only** through pure deterministic functions — no ad-hoc field writes
  scattered across gameplay code.
- **`GoldfishContext`** (`src/core/goldfish_ctx.h`) holds only per-tick
  short-lived data: `input_history[32]` ring buffer, `sparks[MAX_PARTICLES]`
  ring pool, `visible_entity_ids[MAX_VISIBLE]`, `FrameTelemetry`. It **never**
  stores persistent save data.

Any new state must be classified as Elephant or Goldfish before it is written.
Cross-contamination (save data in Goldfish, per-frame scratch in Elephant) is a
blocking review failure.

### II. Host-Testable Core Boundary (NON-NEGOTIABLE)

`src/core/*` must be 100% free of Wii/hardware headers — no `ogc`/`gccore.h`,
no `wiiuse/wpad.h`, no `grrlib.h` — and must compile cleanly with native macOS
`clang` for host unit testing. All game math, fuel decay, collision checks, and
EGM state transitions are core logic and are verified by host tests, not by
manual hardware checks. Hardware verification is reserved for the thin platform
layer only.

### III. Deterministic 60 Hz Simulation

The simulation runs on a fixed 60 Hz tick. Core logic is driven exclusively by
the `world_seed` and the tick counter — no wall-clock reads, no hardware
nondeterminism, no uninitialized memory in `src/core/*`. Given the same seed
and input sequence, two runs must produce identical `FrameTelemetry` output.
Floating-point drift is acceptable only where the balance config explicitly
tolerates it; all gameplay-affecting decisions use integer or seeded-random
paths.

### IV. Hardware I/O Isolation

All Wii device, file, and audio access lives in `src/platform/*` behind narrow,
explicit interfaces: controller polling (WPAD/Nunchuk/Wiimote IR), SD card
read/write (`save.bin`), audio playback (aesndlib), and GX/GRRLIB rendering
calls. Core modules receive plain data (input structs, fuel values) and return
plain data — they never call platform functions directly.

### V. Milestone-Scoped Delivery

The project ships in five milestones (M1–M5, per PRD §7). Each milestone is an
independently testable increment: it must build, pass its host tests, and have
a defined hardware verification step before the next milestone begins. No
milestone may regress a previously verified milestone's acceptance scenarios.

## Technical Constraints & Standards

- **Language/toolchain:** C11 / C++17 compiled with `devkitPPC` (devkitPro);
  host tests compiled with native macOS `clang`.
- **Libraries:** `libogc` (OGC), `libfat` (SD), `aesndlib` (audio), `GRRLIB`
  3D mode over GX (rendering). No other runtime dependencies without a
  constitution amendment.
- **Build:** a single top-level `Makefile` drives both the Wii `.dol` build and
  the host test build; host tests must not require devkitPro.
- **Determinism budgets:** fixed-size arrays only in core structs (no dynamic
  allocation in `src/core/*`); all ring buffers and pools bounded by named
  constants.
- **Performance target:** 60 Hz simulation and rendering on Wii hardware;
  frame budget violations are treated as defects.

## Development Workflow & Quality Gates

1. **Spec-first:** every feature area starts from a spec in `specs/`
   following the Spec Kit workflow (specify → plan → tasks → implement).
2. **Host tests before hardware:** core logic changes must pass native clang
   unit tests before any Wii hardware run.
3. **Build & verify:** each increment must cross-compile with devkitPPC and,
   where hardware behavior changes, be verified in Dolphin/wiiload per the
   `build-and-verify` skill.
4. **EGM compliance check:** code review verifies Principle I (state
   classification) and Principle II (no hardware headers in core) for every
   change touching `src/core/*` or `src/platform/*`.
5. **Milestone gates:** a milestone is complete only when all of its spec's
   acceptance scenarios pass on both host and hardware.

## Governance

This constitution supersedes all other development practices for Night Fire
Wii. Amendments require: (1) a written change to this file, (2) a bumped
semantic version, (3) an updated Sync Impact Report comment, and (4) propagation
to affected Spec Kit templates/commands if their contracts change. All specs,
plans, and tasks must explicitly account for these principles; unresolved
violations block merge. Runtime development guidance lives in `AGENTS.md` and
`.agents/rules/wii-hardware.md`.

## Next Actions

All five milestone specs from ratification have been created under `specs/`.
The next phase per feature is `/speckit-plan` followed by `/speckit-tasks`,
then `/speckit-implement`:

1. **M1 — Engine Skeleton** (`specs/001-engine-skeleton/spec.md`): Makefile/
   devkitPPC toolchain, GRRLIB boot, EGM structs, host test harness, 3D player
   cube, Nunchuk move + Wiimote IR rotate. → `/speckit-plan` → `/speckit-tasks`
2. **M2 — Campfire & HUD** (`specs/002-campfire-hud/spec.md`): campfire with
   fuel decay, dynamic GX lighting tied to fuel, HUD fuel bar + survival timer.
   → `/speckit-plan` → `/speckit-tasks`
3. **M3 — Wood Gathering** (`specs/003-wood-gathering/spec.md`): seed-based
   prop scattering, pickup/carry/stoke loop, spark particle ring pool. →
   `/speckit-plan` → `/speckit-tasks`
4. **M4 — Shadows & Audio** (`specs/004-shadows-audio/spec.md`): shadow
   enemies, flashlight repulsion, aesndlib ambience/stingers. →
   `/speckit-plan` → `/speckit-tasks`
5. **M5 — Persistence & Hardware** (`specs/005-persistence-hw/spec.md`): SD
   `save.bin` persistence, wiiload hardware testing, Nunchuk deadzone tuning. →
   `/speckit-plan` → `/speckit-tasks`

**Version**: 1.0.1 | **Ratified**: 2026-12-18 | **Last Amended**: 2026-12-18