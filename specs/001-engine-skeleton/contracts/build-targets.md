# Contract: Build Targets (top-level `Makefile`)

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18
**Scope**: The single top-level Makefile (Constitution: one Makefile drives both targets).
The current Makefile hard-errors at parse time when `DEVKITPPC` is unset; that guard moves
inside the Wii branch so host targets work without devkitPro (research D10).

## Target summary

| Target | Requires devkitPro? | Output | Behavior |
|---|---|---|---|
| `all` (default) | **yes** | `build/nightfire_wii.dol` (+ `.elf`) | Existing recursive `wii_rules` build, unchanged |
| `test` | no | `build/host/nightfire_host_tests` | clang host build + **run**, exit 0 = pass |
| `check-boundary` | no | — | grep guards (core purity, no heap) |
| `clean` | no | — | removes `build/` entirely |
| `help` | no | — | prints the target table |

## `all` — Wii binary (regression guard)

- Keeps current `DEVKITPPC` check, `wii_rules` include, `TARGET := nightfire_wii`,
  `SOURCES := src src/core src/platform`, `LIBS` line — byte-compatible with the verified
  build. `src/main.c` → `src/platform/main.c` is picked up automatically by the directory
  wildcard (research D11).
- Acceptance: `make all` from clean checkout produces `build/nightfire_wii.dol`
  (FR-001).

## `test` — host test runner (FR-002/SC-001)

- Compiler: `CC_HOST ?= clang`; flags: `-std=c11 -Wall -Wextra -Werror -g
  -ffp-contract=off -Isrc -Isrc/core` (**no** `-I/opt/devkitpro/...` — this is what makes
  any hardware include in `src/core/` a fatal error, research D2).
- Sources: `$(wildcard src/core/*.c) $(wildcard tests/*.c)` → one executable
  `build/host/nightfire_host_tests`, then executed; non-zero exit fails `make test`.
- Runner prints executed-test count (spec scenario: "reporting of test count").
- Runs in <10 s clean (SC-001 budget).
- `make test` must succeed on a machine with **no** `/opt/devkitpro`.

## `check-boundary` — static guards (research D2)

Fails with a named diagnostic on any hit:

```sh
# 1. Hardware headers in core
grep -rnE '#include[[:space:]]*[<"](gccore\.h|ogc|wiiuse/|grrlib)' src/core/
# 2. Heap allocation anywhere in core or platform frame code
grep -rnE '\b(malloc|calloc|realloc|free)[[:space:]]*\(' src/core/ src/platform/
# 3. Banned nondeterminism sources in core
grep -rnE '\b(rand|srand|time|clock|gettimeofday|mach_absolute_time)[[:space:]]*\(' src/core/
```

Each guard prints its rule name before failing (clear diagnostic, not silent degradation).

## `clean` / `help`

- `clean`: `rm -rf build` (both Wii and host trees).
- `help`: default goal list; `make` with no args keeps building the `.dol` (back-compat).

## Acceptance mapping

| Requirement | Target proving it |
|---|---|
| FR-001 `.dol` builds on devkitPro | `make all` |
| FR-002 core compiles/tests natively, no devkitPro | `make test` on a devkitPro-free machine |
| FR-003 core build fails if hardware header included | `make test` (compile error) + `make check-boundary` |
| SC-001 clean host run <10 s | `time make test` from clean |
| SC-003 bit-identical 3,600-tick runs | `make test` (determinism suite) |