# Feature Specification: M5 — Persistence & Hardware

**Feature Branch**: `005-persistence-hw`

**Created**: 2026-12-18

**Updated**: 2026-12-21

**Status**: Implemented (host + Dolphin verified; real-Wii hardware sign-off pending)

**Input**: User description: "Milestone 5 Persistence & Hardware: save.bin best-time persistence with CRC validation, wiiload deployment workflow, and nunchuk deadzone tuning to 0.15 on real hardware"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Best-time persistence with save.bin (Priority: P1)

As a player, I want my best survival time saved to the SD card and shown at launch, so that progress survives power-off and I have a personal-best target.

**Why this priority**: Persistence is the only long-lived player data in the game and the payoff of the whole loop (best time is the score). Constitution Principle I: `best_time_sec` lives in `ElephantState` and is written only through deterministic functions; graceful degradation keeps the game playable without an SD card.

**Independent Test**: A host test runs the serialize/validate/parse functions on byte buffers (no SD hardware): write a save, corrupt each field, load, and assert validation outcomes; a hardware check on Wii/Dolphin writes and reloads `sd:/apps/nightfire_wii/save.bin`.

**Acceptance Scenarios**:

1. **Given** a session that ends with a new best time, **when** the save routine runs, **then** a 16-byte file is written: magic `"NFW1"`, uint32 version, float `best_time_sec`, uint32 CRC32, at `sd:/apps/nightfire_wii/save.bin`.
2. **Given** a valid save file, **when** the game boots, **then** magic, version, and CRC32 are validated and `best_time_sec` is restored into `ElephantState`; the HUD shows `Best: MM:SS`.
3. **Given** a corrupt or missing save (bad magic, bad version, CRC mismatch, truncated/oversized file, no SD), **when** the game boots, **then** it degrades gracefully: RAM-only best time for the session, no crash, no repeated error spam; the HUD shows `Best: --:--` when no valid record exists.
4. **Given** a session that ends equal to or worse than the record, **when** the save routine runs, **then** the existing record is not overwritten.
5. **Given** a session that ends with a strictly better time while SD is unavailable or write-protected, **when** the save routine runs, **then** the in-session `Best: MM:SS` HUD value still updates from RAM and the game ends normally.

---

### User Story 2 - wiiload deployment workflow (Priority: P2)

As a developer, I want a one-command build-deploy-test loop via `wiiload`, so that iteration on real hardware is fast and repeatable.

**Why this priority**: All hardware verification (Dolphin, Wii, audio, deadzone) depends on deployment; documented workflow removes tribal knowledge.

**Independent Test**: From a clean checkout, run the documented deploy command sequence and verify the ELF lands on Dolphin/Wii and boots; the host CI build still passes without any devkitPro toolchain.

**Acceptance Scenarios**:

1. **Given** devkitPro installed, **when** the build command runs, **then** a bootable `.dol`/ELF is produced and `wiiload` transfers it to the Wii (or Dolphin's loader path).
2. **Given** a deployed build, **when** it boots, **then** it reaches the playable scene with no platform errors in the log.
3. **Given** the workflow document, **when** a new developer follows it, **then** they reach a running game without undocumented steps.

---

### User Story 3 - Nunchuk deadzone tuning on hardware (Priority: P3)

As a player, I want the nunchuk analog stick to feel precise on real Wii hardware, so that camera and movement respond to intent, not stick drift.

**Why this priority**: Analog drift on real hardware can make the game unplayable; tuning must be measured on the device, but the value itself is a `BalanceConfig` tunable consumed by core code.

**Independent Test**: On Wii hardware, read raw nunchuk stick values at rest and during slow movement; verify the 0.15 deadzone suppresses rest drift while preserving intentional slow input; a host test verifies deadzone application is pure math in the core.

**Acceptance Scenarios**:

1. **Given** the nunchuk at rest, **when** raw values are read, **then** the applied input is zero (drift below the 0.15 threshold).
2. **Given** intentional slow stick movement above threshold, **when** input is applied, **then** movement responds proportionally with no perceptible lag.
3. **Given** the deadzone value, **when** inspected, **then** it lives in `BalanceConfig` (not hardcoded in the driver), so host tests and hardware builds share one source of truth.

## Edge Cases

- What happens when the SD card fills up or becomes write-protected at save time? The write fails gracefully; the session still ends normally and the best time remains in RAM for that session.
- What happens when two sessions write the save near-simultaneously? Only one process runs at a time on Wii; the file write is atomic-enough (single 16-byte write) and corruption is caught by CRC on next boot.
- What happens if a save from a future version is loaded? Version check fails; graceful degradation to RAM-only records, no crash.
- What happens when the best time is exactly equal to the record? The record is not overwritten (only strictly better times write).
- What happens with a partially written save (power loss mid-write)? CRC32 fails on next boot; graceful degradation applies.
- What happens when the nunchuk is disconnected mid-session? Input reads fall back to zero/neutral; no crash, movement stops.
- What happens if wiiload/Dolphin is unavailable? All core logic remains host-testable; hardware stories degrade to documented manual steps.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-029**: The core MUST define the 16-byte save format — magic `"NFW1"`, uint32 version, float `best_time_sec`, uint32 CRC32 — and pure serialize/validate/parse functions operating on byte buffers, host-testable with native clang.
- **FR-030**: The platform layer MUST write the save to `sd:/apps/nightfire_wii/save.bin` only when the session ends with a strictly better time than the stored record, creating parent directories as needed.
- **FR-031**: At boot, the core MUST load the save via magic, version, and CRC32 validation; on any failure it MUST degrade gracefully to RAM-only records for the session without crashing.
- **FR-032**: The HUD MUST display the loaded best time in `Best: MM:SS` format (`Best: --:--` when no record exists), and a new best MUST update both `ElephantState.best_time_sec` and the save file.
- **FR-033**: A documented deployment workflow MUST exist: devkitPro build producing a bootable `.dol`/ELF, `wiiload` transfer to Wii or Dolphin loader, and boot verification steps.
- **FR-034**: The nunchuk deadzone MUST be `0.15f`, stored in `BalanceConfig`, applied by pure core-side math, and verified on hardware to suppress rest drift while preserving intentional input.
- **FR-035**: The M5 host test suite MUST cover save round-trip, each corruption case (magic, version, CRC, missing file), non-overwrite of equal/worse records, and deadzone boundary behavior, all passing.

## Key Entities

- **save.bin**: 16-byte persistent record at `sd:/apps/nightfire_wii/save.bin`; the only file the game writes.
- **best_time_sec**: Long-lived record in `ElephantState`; the persisted score, displayed as `Best: MM:SS`.
- **save record format**: Magic `"NFW1"` + uint32 version + float best time + uint32 CRC32; the validation contract.
- **BalanceConfig.deadzone**: The 0.15 analog threshold; single source of truth for input filtering.
- **deployment workflow**: Build → `wiiload` → boot-verify pipeline; developer-facing, documented.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-017**: A best time set in one session is visible as `Best: MM:SS` after a full power cycle, verified on Wii or Dolphin.
- **SC-018**: Every corrupt-save variant (bad magic, bad version, CRC mismatch, truncated/oversized file, missing SD) boots to a playable state with no crash and no error spam.
- **SC-019**: A new developer follows the documented workflow and reaches a running game on hardware without undocumented steps.
- **SC-020**: On Wii hardware, nunchuk rest produces zero applied input, and slow intentional movement is preserved with the 0.15 deadzone.
- **SC-021**: The M5 host test suite runs green in under 10 seconds and covers every FR-029…FR-035 behavior with at least one assertion each.

## Assumptions

- The save file is the only persistent write; settings and options do not persist in M5 scope.
- The save path uses `nightfire_wii` (underscore) to match the PRD, hardware rules, and build target; the earlier hyphenated spelling in this spec was a documentation typo corrected during planning.
- CRC32 is computed over the magic+version+payload bytes; exact byte layout is pinned by the plan.
- `wiiload` and devkitPro are assumed installed per the project setup; the workflow documents usage, not installation.
- Deadzone tuning is measured on real Wii hardware; Dolphin provides a secondary check.
- Session-end timing (when best time is committed) is defined in the plan: the round ends when campfire fuel reaches `0.0f`, and the save is attempted once at that point.
- Real-Wii hardware sign-off (wiiload, SD persistence, deadzone feel) is a manual step and may remain pending while host and Dolphin verification are green.
- This spec conforms to Constitution v1.0.1: EGM separation (Principle I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).
