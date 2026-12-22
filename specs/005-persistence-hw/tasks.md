# Tasks: M5 — Persistence & Hardware

**Input**: Design documents from `specs/005-persistence-hw/`

**Prerequisites**: `plan.md`, `spec.md`, `research.md`, `data-model.md`, `contracts/core-api.md`, `contracts/platform-interface.md`, `quickstart.md`

**Tests**: Explicitly requested by FR-035 and SC-021; included in User Story 1 and User Story 3 phases.

> **Status note (2026-12-21):** The M5 lane tasks T001–T012 were completed and merged into `master` (including `main.c` integration and direct `tests/test_main.c` registration). The former "frozen files" restriction applied only during parallel-lane development and is no longer in effect. Remaining work is manual real-Wii hardware sign-off documented in `quickstart.md` V5.

**Original lane constraint (historical)**: `feat/m5-save-codec` avoided edits to `src/core/balance_config.h`, `src/core/elephant_state.h`, `src/core/goldfish_ctx.h`, `src/core/sim.c`, `src/platform/main.c`, `tests/test_main.c`, `Makefile`.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: User story label (`[US1]`, `[US2]`, `[US3]`) for story phases only

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Verify baseline workspace state and frozen-file constraints before adding M5 files.

- [x] T001 Confirm existing core headers and test harness baseline on branch `feat/m5-save-codec` (`src/core/elephant_state.h`, `src/core/balance_config.h`, `tests/test_harness.h`, `Makefile`)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Public core API contract header that both the codec implementation and the platform adapter depend on.

- [x] T002 Create pure C11 header `src/core/save_codec.h` defining `SAVE_BIN_SIZE` (`16u`), `SAVE_MAGIC_LEN` (`4u`), `SAVE_VERSION_OFFSET` (`4u`), `SAVE_BEST_OFFSET` (`8u`), `SAVE_CRC_OFFSET` (`12u`), `SAVE_FORMAT_VERSION` (`1u`), `SAVE_MAGIC_BYTES` (`"NFW1"`), `SaveStatus` enum, and function declarations per `specs/005-persistence-hw/contracts/core-api.md` (include `elephant_state.h` only — MUST NOT include `goldfish_ctx.h` or any hardware header)

**Checkpoint**: `src/core/save_codec.h` ready — core implementation, platform adapter, and tests can proceed.

---

## Phase 3: User Story 1 — Best-time persistence with `save.bin` (Priority: P1) 🎯 MVP

**Goal**: Implement the pure 16-byte little-endian `save.bin` codec with IEEE 802.3 CRC-32 validation, strict-improvement `ElephantState.best_time_sec` commit, thin `libfat` SD adapter, and host unit tests.

**Independent Test**: `env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary` passes with `save codec` tests covering round-trip, wire-byte layout, CRC-32 vector, NULL/truncated/oversized/bad-magic/bad-version/CRC-mismatch/invalid-float rejection, non-overwrite on equal/worse records, and `ElephantState`-only isolation.

### Implementation & Tests for User Story 1

- [x] T003 [US1] Implement `src/core/save_codec.c`: explicit little-endian `u32`/`f32` pack/unpack, pure bitwise IEEE 802.3 CRC-32 (`0xEDB88320u`, init `0xFFFFFFFFu`, xorout `0xFFFFFFFFu`) over bytes `0..11`, `save_encode_best_time()` (reject `NULL`, `NaN`, `±Inf`, `< 0.0f`; canonicalize `-0.0f` to `+0.0f`), `save_decode_best_time()` (validation order: null args → exact size `16` → magic `'N','F','W','1'` → version `1u` → CRC-32 → finite and `>= 0.0f`; leave output untouched on error), `save_commit_best()` (update `es->best_time_sec` iff `isfinite && >= 0.0f && > es->best_time_sec`), `save_encode_from_elephant()`, `save_decode_into_elephant()`, and `save_status_str()`
- [x] T004 [P] [US1] Create thin Wii SD adapter header `src/platform/platform_save.h` defining `PLATFORM_SAVE_DIR_ROOT` (`"sd:/apps"`), `PLATFORM_SAVE_DIR_APP` (`"sd:/apps/nightfire_wii"`), `PLATFORM_SAVE_PATH` (`"sd:/apps/nightfire_wii/save.bin"` — underscore matching PRD/AGENTS/hardware rule, see `research.md` D3), and declarations for `platform_save_init()`, `platform_save_is_ready()`, `platform_save_load()`, and `platform_save_save_if_best()`
- [x] T005 [US1] Implement `src/platform/platform_save.c` using `<fat.h>`, `<sys/stat.h>`, `<errno.h>`, `<stdio.h>` with zero heap allocation and no error spam: `fatInitDefault()` mount check, `mkdir(..., 0755)` ignoring `EEXIST`, oversized-safe `SAVE_BIN_SIZE + 1` stack read delegated to `save_decode_into_elephant()`, and `save_commit_best()` before single 16-byte `fwrite` + `fflush` + `fclose` so RAM record persists if SD fails
- [x] T006 [US1] Create host test suite `tests/test_save_codec.c` covering CRC-32 standard vector (`"123456789"` → `0xCBF43926u`), exact 16-byte little-endian layout, round-trips (`0.0f`, `-0.0f`, fractional, large), NULL args, truncated (`0`, `1`, `15` bytes), oversized (`17` bytes), bad magic, bad/future version (including valid-CRC v2), CRC mismatch (payload flip and CRC flip), invalid floats (`NaN`, `+Inf`, `-Inf`, negative with valid CRC), non-overwrite on equal/worse times, `ElephantState` isolation (other fields untouched, `save_codec.h` does not reference `GoldfishContext`), and `save_status_str()` non-NULL; auto-execute `nf_suite_save_codec_run()` via guarded `__attribute__((constructor))` without editing `tests/test_main.c`

**Checkpoint**: User Story 1 codec, SD adapter, and host tests complete and independently verified via `make test`.

---

## Phase 4: User Story 2 — `wiiload` deployment workflow (Priority: P2)

**Goal**: Provide a complete, repeatable build → `wiiload` / Dolphin deploy → boot-verify workflow document with no undocumented steps.

**Independent Test**: Review `specs/005-persistence-hw/quickstart.md` V2/V3 steps against `Makefile` targets (`all`, `clean`, `test`, `check-boundary`) and `contracts/platform-interface.md` integration checklist.

- [x] T007 [US2] Verify and finalize `wiiload` deployment and SD persistence verification steps in `specs/005-persistence-hw/quickstart.md` (covering `DEVKITPRO`/`DEVKITPPC`, `make clean && make all`, `WIILOAD=tcp:<WII_IP> wiiload build/nightfire_wii.dol`, Dolphin fallback, SD corruption checks, and deferred `main.c` wiring note)

**Checkpoint**: Developer deployment workflow documented and consistent with `Makefile` and `contracts/platform-interface.md`.

---

## Phase 5: User Story 3 — Nunchuk deadzone tuning on hardware (Priority: P3)

**Goal**: Verify `BalanceConfig.analog_deadzone` (`0.15f`) boundary behavior via pure core host tests and document real-hardware drift tuning steps without modifying frozen `balance_config.h`, `elephant_state.h`, or `sim.c`.

**Independent Test**: Deadzone host tests in `tests/test_save_codec.c` pass confirming rest = 0, drift `<= 0.15f` = 0, magnitude `> 0.15f` moves proportionally, and `BalanceConfig.analog_deadzone == 0.15f` is the single source of truth.

- [x] T008 [US3] Add Nunchuk deadzone boundary tests to `tests/test_save_codec.c` exercising `balance_config_default()` and `sim_tick()`: rest `(0, 0)`, sub-threshold drift `(0.14f, 0)`, exact threshold `(0.15f, 0)`, negative drift `(-0.15f, 0)`, diagonal sub-threshold `(0.10f, 0.10f)`, just above threshold `(0.16f, 0)`, and proportional diagonal movement above threshold
- [x] T009 [P] [US3] Verify hardware deadzone verification procedure in `specs/005-persistence-hw/quickstart.md` V4 documents rest-drift observation, slow-movement check, Nunchuk mid-session disconnect, and `BalanceConfig.analog_deadzone` as single source of truth

**Checkpoint**: All three user stories complete — US1 tested in host harness, US2 workflow documented, US3 deadzone boundaries tested and hardware steps documented.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: Verify full host suite, static boundary guards, frozen-file integrity, and commit on `feat/m5-save-codec`.

- [x] T010 Run `env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary` and confirm 0 test failures, 0 assertion failures, and `check-boundary: PASS (3/3 guards)`
- [x] T011 Verify none of the frozen files (`src/core/balance_config.h`, `src/core/elephant_state.h`, `src/core/goldfish_ctx.h`, `src/core/sim.c`, `src/platform/main.c`, `tests/test_main.c`, `Makefile`) were modified via `git diff --name-only`
- [x] T012 Commit M5 lane deliverables on `feat/m5-save-codec` (excluding unrelated pre-existing `.specify/` modifications) and mark completed tasks in `specs/005-persistence-hw/tasks.md`

---

## Dependencies & Execution Order

- **Phase 1 (T001)** → **Phase 2 (T002)** → **Phase 3 (T003–T006)**
  - `T004` (`platform_save.h`) can run in parallel with `T003` (`save_codec.c`) after `T002`.
  - `T005` (`platform_save.c`) depends on `T003` and `T004`.
  - `T006` (`tests/test_save_codec.c`) depends on `T003`.
- **Phase 4 (T007)** can run in parallel with Phase 3 after `T002` (documentation only).
- **Phase 5 (T008)** depends on `T006` (same test file); **T009** runs in parallel with `T008`.
- **Phase 6 (T010–T012)** depends on all prior phases.

## Parallel Example

```text
After T002 (save_codec.h):
  - T003: src/core/save_codec.c
  - T004: src/platform/platform_save.h
  - T007: specs/005-persistence-hw/quickstart.md (US2 verification)
```

## Implementation Strategy

- **MVP First**: Complete T001–T006 (User Story 1) to deliver the tested, pure C11 16-byte codec and thin SD adapter.
- **Incremental Delivery**: Add US2 deployment workflow (T007) and US3 deadzone boundary verification (T008–T009), then run full verification (T010–T012).
- **Total task count**: 12 tasks (`T001`: Setup, `T002`: Foundational, `T003–T006`: US1 [4 tasks], `T007`: US2 [1 task], `T008–T009`: US3 [2 tasks], `T010–T012`: Polish [3 tasks]).
