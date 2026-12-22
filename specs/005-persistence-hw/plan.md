# Implementation Plan: M5 — Persistence & Hardware

**Branch**: `master` (feature spec branch: `005-persistence-hw`) | **Date**: 2026-12-21 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/005-persistence-hw/spec.md`

## Summary

M5 delivers `save.bin` best-time persistence, the `wiiload` deployment workflow,
and Nunchuk deadzone verification while keeping all logic host-testable and
hardware I/O confined to the platform layer:

1. **Pure C11 save codec (`src/core/save_codec.h/.c`)** — fixed 16-byte
   little-endian format (`"NFW1"`, `uint32_t version = 1`, IEEE-754 `float
   best_time_sec`, IEEE 802.3 `uint32_t crc32`), pure encode/decode/validate
   helpers, strict-improvement `save_commit_best()`, and `ElephantState`-only
   helpers (`GoldfishContext` never referenced or persisted).
2. **Thin Wii SD adapter (`src/platform/platform_save.h/.c`)** — `libfat`
   mount, `mkdir` for parent directories, single 16-byte write, oversized-safe
   read, and silent RAM-only fallback when SD is absent, full, or
   write-protected.
3. **Boot/session integration (`src/platform/main.c`)** — `platform_save_init()`
   and `platform_save_load(&g_elephant)` at boot; one-shot
   `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` when
   campfire fuel reaches `0.0f`. The existing HUD path renders the loaded
   `ElephantState.best_time_sec` as `Best: MM:SS` (`Best: --:--` when zero)
   via `src/core/hud_format.c` and `platform_render.c`.
4. **Host unit test suite (`tests/test_save_codec.c`)** — round-trip, wire-byte
   layout, CRC-32 vector, every corruption variant (NULL, truncated, oversized,
   bad magic, bad/future version, CRC mismatch, NaN/Inf/negative), non-overwrite
   on equal/worse times, `ElephantState` isolation, and `0.15f` deadzone
   boundary tests. Registered directly from `tests/test_main.c`.
5. **Hardware workflow & deadzone tuning guide ([quickstart.md](./quickstart.md))**
   — repeatable `make all` → `wiiload` / Dolphin deploy sequence, SD
   persistence checks, and Wii Nunchuk `0.15f` verification protocol.

### Current Implementation Status (2026-12-21)

- **Implemented and merged on `master`**: core codec, platform SD adapter,
  `main.c` boot-load/save-on-empty wiring, HUD best-time display, deadzone core
  math, host tests, and M5 planning/validation docs.
- **Verified today on host**: `env -u DEVKITPPC -u DEVKITPRO make test` →
  **124 test(s) run, 0 failed, 0 assertion failure(s)** (includes 16 M5 tests);
  `make check-boundary` → **PASS (3/3 guards)**.
- **Verified previously in Dolphin**: save creation/reload, corruption and
  missing-SD fallback, and in-session best-time HUD update (evidence in
  [quickstart.md](./quickstart.md)).
- **Remaining manual hardware sign-off**: real Wii deployment via `wiiload`,
  real-SD persistence power-cycle check, and Nunchuk deadzone feel/drift check
  on physical hardware. These cannot be executed from the development host and
  are tracked in [quickstart.md](./quickstart.md) V2–V4.
- **Related open hardware check**: the earlier Dolphin-only GX regression tied
  to runtime PCM `.bss` stores (see `PROGRESS.md`) and `aesnd` playback remain
  to be confirmed on real Wii hardware as part of the M5 hardware test pass.

### Deviations & Constraints

- **Path spelling**: Uses `sd:/apps/nightfire_wii/save.bin` (underscore)
  matching `.spec/prd.md` §6, `AGENTS.md` §6, `.agents/rules/wii-hardware.md`
  §6, and `Makefile` (`TARGET := nightfire_wii`). The earlier hyphenated
  spelling in `spec.md` was corrected during this plan refresh. See
  [research.md](./research.md) D3.
- **Integration history**: M5 was developed on `feat/m5-save-codec` with a
  temporary frozen-file boundary, then merged into `master`; the integration
  commit wired `main.c` and `tests/test_main.c`. The frozen-file restriction no
  longer applies.

## Technical Context

**Language/Version**: C11 (`-std=c11 -Wall -Wextra -Werror -ffp-contract=off` on host tests; `-std=c11 -Wall -Wextra` on `devkitPPC`).

**Primary Dependencies**: Core codec has zero dependencies beyond standard C11 headers (`<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<math.h>`, `<string.h>`) and `elephant_state.h`. Platform adapter uses `libfat` (`<fat.h>`), `<sys/stat.h>`, `<errno.h>`, `<stdio.h>`. No new libraries or assets.

**Storage**: Single 16-byte file at `sd:/apps/nightfire_wii/save.bin` (optional; graceful RAM-only fallback). Only `ElephantState.best_time_sec` is persisted.

**Testing**: Existing zero-dependency host harness (`env -u DEVKITPPC -u DEVKITPRO make test`) with `tests/test_save_codec.c` registered in `tests/test_main.c`; static `make check-boundary` guards. Manual Wii/Dolphin hardware checks in `quickstart.md`.

**Target Platform**: Nintendo Wii (PowerPC GEKKO, big-endian) + macOS host (arm64/x86_64, little-endian). Explicit little-endian wire packing ensures cross-platform binary compatibility.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test binary (`build/host/nightfire_host_tests`).

**Performance Goals**: Codec runs only at boot and session end (never per frame); zero frame-loop overhead. Host test suite finishes well under 10 s (SC-021).

**Constraints**: Zero heap allocation in `src/core/` and `src/platform/` (`check-boundary` guard 2); zero hardware headers in `src/core/` (guard 1); zero nondeterministic calls in `src/core/` (guard 3); `GoldfishContext` never persisted.

**Scale/Scope**: ~170 LOC core codec, ~110 LOC platform SD adapter, ~330 LOC host tests, plus boot integration and planning/quickstart docs.

## Constitution Check

*GATE: Evaluated before Phase 0 and re-checked post-Phase 1 design.*

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | Only `ElephantState.best_time_sec` is serialized. `save_codec.h` does not include `goldfish_ctx.h`; `GoldfishContext` is never persisted. Mutations go through `save_commit_best()` / `save_decode_into_elephant()`. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | `src/core/save_codec.h/.c` uses pure standard C11 with zero hardware headers; compiled and tested via native clang in `make test`. `make check-boundary` is 3/3 green. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Bitwise CRC-32 and explicit little-endian encoding are 100% deterministic across host and PowerPC Wii. No wall clock, no RNG, no uninitialized memory. Codec never runs inside the 60 Hz tick. |
| IV | Hardware I/O Isolation | ✅ PASS | All `libfat` / `fopen` / `mkdir` calls live exclusively in `src/platform/platform_save.c`; boot/session save calls are in `src/platform/main.c`. Core operates purely on byte buffers and `ElephantState*`. |
| V | Milestone-Scoped Delivery | ✅ PASS | Scoped to M5 persistence codec, thin SD adapter, integration, tests, deadzone verification, and `wiiload` workflow doc. Does not regress M1–M4 host suites. |

**Result: PASS — no violations.**

## Project Structure

### Documentation (this feature)

```text
specs/005-persistence-hw/
├── spec.md
├── plan.md                              # This file
├── research.md                          # Phase 0 decisions & deviations
├── data-model.md                        # 16-byte wire format & EGM classification
├── quickstart.md                        # Host test, wiiload deploy, SD & deadzone checks
├── checklists/
│   └── requirements.md                  # Spec quality validation checklist
├── contracts/
│   ├── core-api.md                      # src/core/save_codec.h contract
│   └── platform-interface.md            # src/platform/platform_save.h contract
└── tasks.md                             # Phase 2 output (/speckit-tasks)
```

### Source Code (repository root)

```text
src/
├── core/
│   ├── save_codec.h                     # pure C11 16-byte save codec API
│   └── save_codec.c                     # LE packing, CRC-32, encode/decode/commit
└── platform/
    ├── platform_save.h                  # thin Wii SD adapter interface
    ├── platform_save.c                  # libfat + mkdir + 16-byte R/W adapter
    ├── main.c                           # boot load + save-on-empty integration
    └── platform_render.c                # renders HUD best_time_sec via hud_format

tests/
├── test_save_codec.c                    # codec, corruption, non-overwrite & deadzone tests
└── test_main.c                          # registers nf_suite_save_codec_run()
```

**Structure Decision**: Single-project layout matching the existing `src/core` + `src/platform` split. All M5 files follow the established EGM boundary and are already merged on `master`.

## Complexity Tracking

> No Constitution Check violations. No complexity exceptions required.
