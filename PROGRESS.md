# Progress

- **Goal:** M3 lane (feat/m3-scatter): plan + tasks + implement deterministic seeded prop scattering for specs/003-wood-gathering; verify `env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary`; commit on feat/m3-scatter.
- **Updated:** 2026-12-20 11:33
- **Status:** ready_for_review
- **Branch / Commit:** feat/m3-scatter @ lane commit on top of f547975 (see `git log -1`)

## Plan & State
- [x] speckit-plan: plan.md, research.md, data-model.md, contracts/{core-api,platform-interface}.md, quickstart.md (no .specify/extensions.yml → no hooks)
- [x] speckit-tasks: specs/003-wood-gathering/tasks.md (9 tasks, all checked)
- [x] T001 baseline: 32 tests pass, boundary 3/3
- [x] T002 src/core/prop_scatter.h (ScatterConfig, scatter_config_default, prop_scatter_generate, prop_scatter_apply)
- [x] T003 tests/test_egm_state.c: 9 scatter rule/shape tests + RUN_TEST registration
- [x] T004 tests/test_determinism.c: 4 scatter determinism tests + RUN_TEST registration
- [x] T005 src/core/prop_scatter.c: bounded rejection sampling on CoreRng; memset zero-fill; clamp MAX_PROPS; apply writes only static_props
- [x] T006 host tests: 45 test(s) run, 0 failed, 0 assertion failure(s) (32 baseline + 13 new)
- [x] T007 make check-boundary: PASS (3/3 guards)
- [x] T008 make all: build/nightfire_wii.dol built (prop_scatter.c cross-compiles)
- [x] T009 quickstart V1–V6 checks done, tasks.md ticked, PROGRESS.md updated, committed on feat/m3-scatter

## Key Files Touched
- `src/core/prop_scatter.h` — NEW scatter API + ScatterConfig
- `src/core/prop_scatter.c` — NEW pure generator + apply
- `tests/test_egm_state.c` — +9 scatter rule/shape tests
- `tests/test_determinism.c` — +4 scatter determinism tests
- `specs/003-wood-gathering/{plan,research,data-model,quickstart,tasks}.md` — plan artifacts
- `specs/003-wood-gathering/contracts/{core-api,platform-interface}.md` — contracts
- `PROGRESS.md` — this file

## Verification & Errors
- **Last command:** `env -u DEVKITPPC -u DEVKITPRO make test` -> PASS (45 test(s) run, 0 failed, 0 assertion failure(s))
- **Also:** `make check-boundary` -> PASS (3/3 guards); `make all` -> PASS (nightfire_wii.dol)
- **Active blocker:** none
- **Do not retry:** editing tests/test_main.c / Makefile / read-only headers (lane hard rules)

## Decisions & Constraints
- Read-only lane files untouched: src/core/balance_config.h, src/core/elephant_state.h, src/core/goldfish_ctx.h, src/core/sim.c, src/platform/main.c, tests/test_main.c, Makefile
- Deviations reported: (1) FR-016 tunables live in frozen ScatterConfig table (32/2.0/4.0/0.25/32) because balance_config.h is read-only and lacks scatter fields; (2) US2 carry/stoke and US3 sparks deferred (need sim.c/goldfish_ctx.h/main.c edits, read-only here); (3) scatter tests appended to existing suites because test_main.c suite registration is read-only
- Algorithm: CoreRng seeded from world_seed; x,z=(u*2-1)*half; reject iff x²+z²<excl² or pair dist²<spacing²; kind draw after accept (< log_fraction → 1); stop on attempt budget exhaustion; zero-fill incl. padding for memcmp safety
- No new test files; all 13 scatter tests registered in existing nf_suite_egm_state_run / nf_suite_determinism_run

## Resume Pointer
1. Read this file and `git status -s`.
2. Lane complete — next lanes: wire prop_scatter_apply into src/platform/main.c (contracts/platform-interface.md) and implement US2/US3.

After compaction or context reset, resume strictly from PROGRESS.md and git status -s; do not re-read files marked complete unless a test fails.
