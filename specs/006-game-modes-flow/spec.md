# Feature Specification: M6 — Game Modes & Flow

**Feature Branch**: `006-game-modes-flow`

**Created**: 2026-12-22

**Status**: Draft

**Input**: User description: "M6 game modes and game flow: Survival, Chill, Hardcore modes with mode select, pause/restart, game over, dash and swing controls"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Choose a game mode at launch (Priority: P1)

As a player, I want to pick between Survival, Chill, and Hardcore before a session starts, so that I can choose a tense arcade challenge or a relaxed gathering experience depending on my mood.

**Why this priority**: Modes change the core rules of the session and are the main new player-facing feature. The game currently starts immediately in one fixed ruleset; without mode selection the other flow features have nothing to branch on.

**Independent Test**: A host test drives the flow from boot to mode select to session start for each mode and asserts that the chosen mode is active, the mode rules differ as specified, and Survival matches the M1–M5 baseline. On Wii/Dolphin, boot the game and confirm the mode-select screen appears instead of an automatic session start.

**Acceptance Scenarios**:

1. **Given** the game boots, **when** no input has been given yet, **then** a mode-select screen is shown with Survival highlighted by default and all available modes listed.
2. **Given** the mode-select screen, **when** the player moves the selection and confirms with the interact button, **then** a fresh session starts in the selected mode.
3. **Given** Survival is selected, **when** the session runs, **then** fuel drain, difficulty scaling, enemies, gathering/stoking, sparks, audio, HUD, and best-time rules match the existing M1–M5 behavior.
4. **Given** Chill is selected, **when** the session runs, **then** shadow enemies are absent and never end the session, fuel drains more slowly than Survival, and gathering/stoking/carry/sparks/audio remain available.
5. **Given** Hardcore is selected, **when** the session runs, **then** fuel drains faster and enemy pressure is greater than Survival, while the standard controls and gathering/stoking loop remain available.
6. **Given** a mode has a saved best time, **when** the mode-select screen is shown, **then** that mode's best time is displayed (or a placeholder when no record exists).

---

### User Story 2 - Pause, restart, and game-over flow (Priority: P2)

As a player, I want to pause, restart the current mode, and see a clear game-over screen with retry or mode-change options, so that sessions feel complete and I am never stuck in a frozen screen.

**Why this priority**: The game currently has no pause menu or restart loop; once the campfire reaches zero the session just continues rendering. Mode selection also needs a way back after a round ends.

**Independent Test**: A host test drives Playing → Paused → Playing, Playing → Restart, and Playing → Game Over → Retry/Change Mode, asserting that pause freezes all simulation state, restart resets the session for the same mode, and game over preserves the final result while stopping the simulation. Verify the same transitions on Wii/Dolphin.

**Acceptance Scenarios**:

1. **Given** a running session, **when** the pause button (`+` or `Home`) is pressed, **then** simulation freezes: fuel, timer, enemies, sparks, cooldowns, and audio cues do not advance.
2. **Given** a paused session, **when** Resume is selected, **then** the session continues from the exact pre-pause state.
3. **Given a paused session, **when** Restart is selected, **then** a fresh session begins in the same mode with initial fuel, timer, props, enemies, carried wood, sparks, and cooldowns reset, while best times are preserved.
4. **Given a paused session, **when** Change Mode is selected, **then** the game returns to the mode-select screen.
5. **Given a running session whose campfire reaches zero fuel, **when** the session ends, **then** the simulation freezes and a game-over screen shows the final survival time, the mode's best time, and whether a new record was set.
6. **Given the game-over screen, **when** the player selects Retry, **then** a fresh session starts in the same mode; **when** the player selects Change Mode, **then** the mode-select screen is shown.

---

### User Story 3 - Per-mode best-time persistence (Priority: P2)

As a player, I want each mode to keep its own best time across power cycles, so that Chill and Hardcore scores do not overwrite or get compared against my Survival record.

**Why this priority**: Modes are only meaningful for time-attack if each mode has its own record. Existing M5 saves must continue to work for current players.

**Independent Test**: A host test encodes/decodes per-mode records, simulates a legacy v1 save, corrupts each mode's record, and asserts independent strict-improvement behavior and graceful fallback. On Wii/Dolphin, set a record in one mode, power cycle, and confirm only that mode shows the saved best.

**Acceptance Scenarios**:

1. **Given** a new best in any mode, **when** the session ends, **then** only that mode's best time is updated and persisted.
2. **Given** an existing legacy save with a single best time, **when** the game boots, **then** that value is loaded as the Survival best time and other modes start with no record.
3. **Given** a save with a corrupt, missing, or future-version record, **when** the game boots, **then** the game still reaches the mode-select screen and degrades gracefully to RAM-only records (corrupt/future files are rejected as a whole) without crashing or error spam.
4. **Given** a session ending equal to or worse than that mode's record, **when** the session ends, **then** the stored record is not overwritten.

---

### User Story 4 - Dash/repel and swing-to-interact controls (Priority: P3)

As a player, I want a short dash/repel on `B` or `Z` and a Wiimote swing gesture as an alternative to `A`, so that the controls described in the PRD are complete and feel responsive.

**Why this priority**: These are the remaining PRD control bindings; they add skill expression and reduce reliance on a single button. They build on the existing input ring buffer and must stay deterministic and host-testable.

**Independent Test**: Host tests feed scripted inputs into the core and assert dash cooldown/movement/enemy repulsion rules, and assert that a deliberate accelerometer swing in the input history triggers the same interact action as `A` while noise below threshold does not. Verify on Wii/Dolphin that `A` still works.

**Acceptance Scenarios**:

1. **Given** the player presses `B` or `Z` while the dash/repel cooldown is ready, **when** the tick runs, **then** a deterministic dash/repel effect occurs and the cooldown starts; pressing again during cooldown does nothing.
2. **Given** an enemy within the dash/repel area, **when** the effect triggers, **then** the enemy is pushed away deterministically per the configured rule; enemies outside are unaffected.
3. **Given** the player performs a deliberate Wiimote swing while the swing gesture is ready, **when** the tick runs, **then** the same context-sensitive gather/stoke action as `A` is triggered and the gesture debounces to one action per swing.
4. **Given** small accelerometer noise below the swing threshold, **when** ticks run, **then** no interact action is triggered.
5. **Given** the `A` button, **when** pressed, **then** the existing interact behavior continues to work unchanged.
6. **Given** dash cooldown or swing readiness, **when** inspected, **then** the thresholds/cooldowns live in the shared balance configuration rather than being hardcoded in the platform driver.

## Edge Cases

- What happens when `Home` is pressed during gameplay? It opens the pause menu rather than immediately exiting; the pause menu provides an explicit Exit option.
- What happens when pause is requested on the game-over screen or mode-select screen? It is ignored; pause only applies to an active session.
- What happens when restart is chosen while paused? The paused state ends and a fresh session begins immediately in the same mode.
- What happens to the best time when restarting or changing modes? Best times persist; restart only resets the current session.
- What happens when a mode has no saved record? Its best time shows as a placeholder (`--:--`) and the first valid session end can set it.
- What happens if a legacy v1 save is present? It loads as the Survival record; other modes show no record.
- What happens if a future-version save is present? The game ignores it and boots into RAM-only records without crashing.
- What happens if SD is absent or write-protected? Per-mode records still update in RAM for the current session and degrade silently on disk.
- What happens in Chill mode when the session reaches zero fuel? The same game-over flow applies (final time, best, retry/change mode), but no enemy contact occurs.
- What happens if the Nunchuk is disconnected in the mode-select or pause menu? Navigation remains usable with buttons; no crash.
- What happens if a swing occurs while paused or during game over? Input is ignored until gameplay resumes.
- What happens if `B`/`Z` is pressed repeatedly during cooldown? Inputs are ignored until cooldown elapses; no queued dash fires later.
- What happens if a swing and `A` occur on the same tick? Only one interact action is executed per tick.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-036**: The game MUST offer at least three selectable modes — Survival, Chill, and Hardcore — with Survival as the default.
- **FR-037**: At boot the game MUST show a mode-select screen instead of automatically starting a session; it MUST display each mode's name, a short description, and its best time, and MUST allow controller selection and confirmation.
- **FR-038**: Survival MUST preserve the existing M1–M5 gameplay rules unchanged (fuel drain and difficulty scaling, enemies, gathering/stoking, sparks, audio, HUD, and best-time rules).
- **FR-039**: Chill MUST disable enemy threat entirely and reduce fuel drain relative to Survival while keeping the gathering/stoking/carry/sparks/audio loop available.
- **FR-040**: Hardcore MUST increase fuel drain and enemy pressure relative to Survival while keeping the standard controls and gathering/stoking loop available.
- **FR-041**: The game MUST support pausing an active session, freezing all simulation state and audio cues, and resuming from the exact pre-pause state; pause MUST be accessible via `+` or `Home`.
- **FR-042**: The game MUST support restarting the current mode from the pause menu, resetting all per-session state deterministically while preserving best times.
- **FR-043**: When a session ends (campfire fuel reaches zero), the game MUST freeze the simulation and show a game-over screen with the final time, that mode's best time, a new-record indicator when applicable, and Retry / Change Mode choices.
- **FR-044**: Best times MUST be tracked and persisted independently per mode, with backward-compatible loading of the existing single-record M5 save as the Survival record and graceful degradation for corrupt/missing/future saves.
- **FR-045**: Pressing `B` or `Z` MUST trigger a short deterministic dash/repel effect with a cooldown stored in the shared balance configuration, repelling enemies within the configured area without affecting enemies outside it.
- **FR-046**: A deliberate Wiimote swing MUST trigger the same context-sensitive interact action as `A`, detected deterministically from the existing accelerometer input-history ring buffer, with threshold/debounce tunables in the shared balance configuration; `A` MUST remain functional.
- **FR-047**: The M6 host test suite MUST cover mode rules, mode-select/flow transitions, pause/restart/game-over behavior, per-mode persistence and v1 migration, dash/repel cooldown and effects, and swing-gesture detection/threshold/debounce, with all existing M1–M5 suites still passing.

### Key Entities

- **Game mode**: A named ruleset (`Survival`, `Chill`, `Hardcore`) defining drain scaling, enemy presence/pressure, and related tunables; selectable at launch and changeable from pause/game over.
- **Game-flow screen state**: Transient session state (`ModeSelect`, `Playing`, `Paused`, `GameOver`) controlling which simulation updates and input actions are active; never persisted.
- **Per-mode best record**: The best survival time for each mode; long-lived player data persisted to the SD card.
- **Dash/repel state**: Transient cooldown and effect data for the `B`/`Z` ability; never persisted.
- **Swing gesture state**: Transient accelerometer history/debounce state used to detect deliberate swings; never persisted.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-022**: A player can boot, see the mode-select screen, choose any of the three modes, and be in a running session with at most three controller inputs, verified on Wii/Dolphin.
- **SC-023**: Mode differences are measurable: Survival matches the pre-M6 baseline, Chill produces no enemy contact and a lower fuel-drain rate, and Hardcore produces a higher drain rate and greater enemy pressure, all verified by host tests.
- **SC-024**: Pausing produces zero simulation drift (timer/fuel/enemy positions unchanged on resume), and restarting returns the session to its exact initial state while preserving best times.
- **SC-025**: Reaching zero fuel displays the game-over screen with final time, mode best, and a new-record indicator, and both Retry and Change Mode work on Wii/Dolphin.
- **SC-026**: Per-mode best times survive a full power cycle independently, a legacy v1 save loads as Survival, and corrupt/missing/future saves boot cleanly to the mode-select screen without error spam.
- **SC-027**: Dash/repel triggers only when off cooldown and repels only enemies in range; a deliberate swing triggers one interact action while noise below threshold does not; `A` remains functional on hardware.
- **SC-028**: The M6 host test suite runs green in under 10 seconds and covers every FR-036…FR-047 behavior with at least one assertion each, with zero regressions in the M1–M5 suites.

## Assumptions

- M6 introduces three modes: Survival (default, current rules), Chill (no enemies, slower fuel drain), and Hardcore (faster fuel drain, increased enemy pressure). Exact tunables are pinned in `research.md` D1 / `data-model.md` §1 and `BalanceConfig` (Survival = baseline; Chill base drain 0.5/s, difficulty 0.025/s², 0 enemies; Hardcore base drain 1.5/s, difficulty 0.075/s², 8 enemies, approach 0.25–2.5 u/s).
- "Chill" still ends when fuel reaches zero so it shares the same game-over flow; it is relaxed through reduced drain and no enemies rather than an infinite session.
- Mode selection and menus use the existing Wiimote/Nunchuk inputs; menu navigation is D-pad/button based and does not require IR pointing or a Nunchuk stick.
- The pause button is `+` or `Home`; `Home` opens the pause menu instead of immediately exiting the application, and the pause menu includes an explicit Exit option.
- Best times are persisted per mode. Extending the save format for multiple records is a planning decision, with v1 saves loaded as the Survival record.
- Modes and flow state are classified per Constitution I: mode/persistent records are Elephant-side, while screen state, dash cooldown, and swing history are Goldfish-side and never persisted.
- All new gameplay logic is deterministic and host-testable with native clang; hardware verification (menu navigation, pause/game-over screens, controls, per-mode SD persistence) is manual on Wii/Dolphin.
- This spec conforms to Constitution v1.0.1: EGM separation (I), host-testable core (II), deterministic 60 Hz sim (III), hardware I/O isolation (IV), and milestone-scoped delivery (V).
