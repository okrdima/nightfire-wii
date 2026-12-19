# Implementation Plan: M5 — Persistence & Hardware

**Branch**: `feat/m5-save-codec` (spec branch: `005-persistence-hw`) | **Date**: 2026-12-19 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/005-persistence-hw/spec.md`

## Summary

M5 delivers `save.bin` best-time persistence, the `wiiload` deployment workflow, and host-side deadzone boundary verification while respecting the strict parallel-lane file boundary on `feat/m5-save-codec`:

1. **Pure C11 save codec (`src/core/save_codec.h/.c`)** — fixed 16-byte little-endian format (`"NFW1"`, `uint32_t version = 1`, IEEE-754 `float best_time_sec`, IEEE 802.3 `uint32_t crc32`), pure encode/decode/validate helpers, strict-improvement `save_commit_best()`, and `ElephantState`-only helpers (`GoldfishContext` never referenced or persisted).
2. **Thin Wii SD adapter (`src/platform/platform_save.h/.c`)** — `libfat` mount, `mkdir` for parent dirs, single 16-byte write, oversized-safe read, and silent RAM-only fallback when SD is absent, full, or write-protected.
3. **Host unit test suite (`tests/test_save_codec.c`)** — round-trip, wire-byte layout, CRC-32 vector, every corruption variant (NULL, truncated, oversized, bad magic, bad/future version, CRC mismatch, NaN/Inf/negative), non-overwrite on equal/worse times, `ElephantState` isolation, and `0.15f` deadzone boundary tests.
4. **Hardware workflow & deadzone tuning guide ([quickstart.md](./quickstart.md))** — repeatable `make all` → `wiiload` / Dolphin deploy sequence and Wii Nunchuk `0.15f` verification protocol.

### Deviations & Lane Constraints

- **Path spelling**: Uses `sd:/apps/nightfire_wii/save.bin` (underscore) matching `.spec/prd.md` §6, `AGENTS.md` §6, `.agents/rules/wii-hardware.md` §6, and `Makefile` (`TARGET := nightfire_wii`), rather than the hyphenated `sd:/apps/nightfire-wii/save.bin` in `spec.md`. See [research.md](./research.md) D3.
- **Frozen files** (not edited on this lane): `src/core/balance_config.h`, `src/core/elephant_state.h`, `src/core/goldfish_ctx.h`, `src/core/sim.c`, `src/platform/main.c`, `tests/test_main.c`, `Makefile`.
- **Deferred integration**: Wiring `platform_save_init()` / `platform_save_load()` / `platform_save_save_if_best()` into `src/platform/main.c` and displaying `Best: MM:SS` in HUD (FR-032) are documented in [contracts/platform-interface.md](./contracts/platform-interface.md) for post-merge integration with M2–M4.
- **Test registration**: Because `tests/test_main.c` is frozen, `tests/test_save_codec.c` invokes `nf_suite_save_codec_run()` via a host-only `__attribute__((constructor))` hook guarded so it can be cleanly moved into `tests/test_main.c` after merge. See [research.md](./research.md) D6.

## Technical Context

**Language/Version**: C11 (`-std=c11 -Wall -Wextra -Werror -ffp-contract=off` on host tests; `-std=c11 -Wall -Wextra` on `devkitPPC`).

**Primary Dependencies**: Core codec has zero dependencies beyond standard C11 headers (`<stddef.h>`, `<stdint.h>`, `<stdbool.h>`, `<math.h>`, `<string.h>`) and `elephant_state.h`. Platform adapter uses `libfat` (`<fat.h>`), `<sys/stat.h>`, `<errno.h>`, `<stdio.h>`.

**Storage**: Single 16-byte file at `sd:/apps/nightfire_wii/save.bin` (optional; graceful RAM-only fallback).

**Testing**: Existing zero-dependency host harness (`env -u DEVKITPPC -u DEVKITPRO make test`). New suite `tests/test_save_codec.c` auto-runs via constructor hook without modifying `tests/test_main.c`.

**Target Platform**: Nintendo Wii (PowerPC GEKKO, big-endian) + macOS host (arm64/x86_64, little-endian). Explicit little-endian wire packing ensures cross-platform binary compatibility.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test binary (`build/host/nightfire_host_tests`).

**Performance Goals**: Codec runs only at boot and session end (never per frame); zero frame-loop overhead. Host test suite finishes in well under 10 s (SC-021).

**Constraints**: Zero heap allocation in `src/core/` and `src/platform/` (`check-boundary` guard 2); zero hardware headers in `src/core/` (guard 1); zero nondeterministic calls in `src/core/` (guard 3); `GoldfishContext` never persisted.

**Scale/Scope**: ~170 LOC core codec, ~110 LOC platform SD adapter, ~260 LOC host tests, plus planning/quickstart docs.

## Constitution Check

*GATE: Evaluated before Phase 0 and re-checked post-Phase 1 design.*

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | Only `ElephantState.best_time_sec` is serialized. `save_codec.h` does not include `goldfish_ctx.h`; `GoldfishContext` is never persisted. Mutations go through `save_commit_best()` / `save_decode_into_elephant()`. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | `src/core/save_codec.h/.c` uses pure standard C11 with zero hardware headers; compiled and tested via native clang in `make test`. `make check-boundary` stays 3/3 green. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Bitwise CRC-32 and explicit little-endian encoding are 100% deterministic across host and PowerPC Wii. No wall clock, no RNG, no uninitialized memory. Codec never runs inside the 60 Hz tick. |
| IV | Hardware I/O Isolation | ✅ PASS | All `libfat` / `fopen` / `mkdir` calls live exclusively in `src/platform/platform_save.c`. Core operates purely on byte buffers and `ElephantState*`. |
| V | Milestone-Scoped Delivery | ✅ PASS | Scoped to M5 persistence codec, thin SD adapter, tests, deadzone boundary verification, and `wiiload` workflow doc. No edits to M1–M4 frozen files. |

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
├── contracts/
│   ├── core-api.md                      # src/core/save_codec.h contract
│   └── platform-interface.md            # src/platform/platform_save.h contract
└── tasks.md                             # Phase 2 output (/speckit-tasks)
```

### Source Code (repository root)

```text
src/
├── core/
│   ├── save_codec.h                     # NEW: pure C11 16-byte save codec API
│   └── save_codec.c                     # NEW: LE packing, CRC-32, encode/decode/commit
└── platform/
    ├── platform_save.h                  # NEW: thin Wii SD adapter interface
    └── platform_save.c                  # NEW: libfat + mkdir + 16-byte R/W adapter

tests/
└── test_save_codec.c                    # NEW: codec, corruption, non-overwrite & deadzone tests
```

Frozen (explicitly untouched):
- `src/core/balance_config.h`
- `src/core/elephant_state.h`
- `src/core/goldfish_ctx.h`
- `src/core/sim.c`
- `src/platform/main.c`
- `tests/test_main.c`
- `Makefile`
