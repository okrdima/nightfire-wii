# Night Fire Wii — Project Context & EGM Architecture

You are building **Night Fire Wii**, an arcade Low-Poly 3D survival game for Nintendo Wii using C11/C++17, `devkitPro` (`devkitPPC`), `libogc`, and `GRRLIB` (3D mode over `GX`).

Full product requirements are defined in @[PRD](.spec/prd.md).

## Core Architectural Pattern: Elephant-Goldfish Model (EGM)
Strictly separate persistent world invariants from per-frame transient context:
1. **`ElephantState` (`src/core/elephant_state.h`):** Long-lived state (`world_seed`, `best_time_sec`, `session_time_sec`, `campfire_fuel`, `static_props[MAX_PROPS]`, `BalanceConfig`). Mutated only via pure deterministic functions.
2. **`GoldfishContext` (`src/core/goldfish_ctx.h`):** Per-tick (60 Hz) short-lived context (`input_history[32]` ring buffer, `sparks[MAX_PARTICLES]` ring pool, `visible_entity_ids[MAX_VISIBLE]`, `FrameTelemetry`). Never stores persistent save data.

## Host-Testable Core Boundary
- Keep `src/core/*` 100% free of `ogc`/`gccore.h`, `wiiuse/wpad.h`, and `grrlib.h` headers.
- All game math, fuel decay, collision checks, and EGM state transitions must compile cleanly with native macOS `clang` for fast host unit testing, while `src/platform/*` handles Wii hardware I/O.

## Build & Test Workflow
Prerequisites: Xcode command line tools (`clang`) for host tests; devkitPro
(`DEVKITPPC`, `/opt/devkitpro`) is needed **only** for the Wii `.dol` build.

```sh
make all                              # Wii build -> build/nightfire_wii.dol (needs devkitPPC)
env -u DEVKITPPC -u DEVKITPRO make test  # host unit tests with native clang (no devkitPro)
make check-boundary                   # grep guards: core purity, no heap, no nondeterminism
make clean                            # remove build/ (Wii + host artifacts)
make help                             # target summary
```

`make test` compiles `src/core/*.c` plus `tests/*.c` into
`build/host/nightfire_host_tests` with `-std=c11 -ffp-contract=off -Isrc -Isrc/core`
and no devkitPro include paths, so any hardware header in `src/core/` is a fatal
error. `make check-boundary` prints each guard rule and fails loudly on violation.
Validation guide: `specs/001-engine-skeleton/quickstart.md`.
