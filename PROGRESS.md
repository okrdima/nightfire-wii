# Progress

- **Goal:** M3 (Wood Gathering) complete on `master`: seeded scatter (US1), pickup/carry/stoke (US2), spark burst (US3), FR-016 tunables in `BalanceConfig`.
- **Updated:** 2026-12-20 11:40
- **Status:** complete
- **Branch / Commit:** master (changes pending commit on top of 05e9650)

## Plan & State
- [x] US1 scatter merged from `feat/m3-scatter` @ c27fb14 (merge f589b80, wiring 05e9650)
- [x] FR-016 fold: scatter tunables moved into `BalanceConfig`; `ScatterConfig` removed; US1 layout bit-identical
- [x] US2 core: `src/core/wood_gathering.h/.c` (nearest pickup, inclusive range, carry cap, branch +15 / log +30 stoke clamp 100, A-button context action, carry speed penalty)
- [x] Goldfish transient carry stack: `MAX_CARRIED=8`, `carried_kinds[]`, `carried_count`; `sizeof(GoldfishContext)=5152`
- [x] US3 core: `src/core/spark.h/.c` (deterministic burst, lifetimes/count from `BalanceConfig`, ring wrap, gravity/expiry, Goldfish-only writes)
- [x] `sim.c` wiring: carry penalty, spark update, `SIM_BUTTON_INTERACT` (0x0008 = WPAD_BUTTON_A), same-tick light refresh after stoke
- [x] HUD: `hud_format_carried`, `hud_snapshot_build_gc`, `carried_text` (M2 `hud_snapshot_build` signature preserved)
- [x] Platform render: props as branch/log cubes, sparks as warm cubes, bottom-left `C/L` carried text
- [x] Tests: `tests/test_wood_gathering.c` (19 tests) registered in `test_main.c`; updated layout/config pins and scatter tests to `BalanceConfig`
- [x] Gates: 102 tests pass, boundary PASS 3/3, Wii build 0 warnings
- [x] Dolphin: props + `0/3` HUD at boot; scripted pickup `1/3`; stoke spark burst + `0/3` (temp script reverted)

## Key Files Touched
- `src/core/balance_config.h`, `elephant_state.c` — M3 tunables/defaults
- `src/core/prop_scatter.h/.c` — FR-016 fold to `BalanceConfig`
- `src/core/goldfish_ctx.h` — transient carried stack
- `src/core/wood_gathering.h/.c` — NEW US2 transitions
- `src/core/spark.h/.c` — NEW US3 burst/update
- `src/core/sim.h/.c` — tick wiring + `SIM_BUTTON_INTERACT`
- `src/core/hud_format.h/.c` — carried formatting/snapshot
- `src/platform/platform_render.h/.c` — props/sparks/carried HUD
- `tests/test_wood_gathering.c` — NEW suite (19 tests)
- `tests/test_egm_state.c`, `test_determinism.c`, `test_main.c` — pins/suite registration
- `specs/003-wood-gathering/*` — post-merge completion notes

## Verification & Errors
- **Last command:** `env -u DEVKITPPC -u DEVKITPRO make test` -> PASS (102 test(s) run, 0 failed, 0 assertion failure(s))
- **Also:** `make check-boundary` -> PASS (3/3); `make clean && make all` -> 0 warnings, `.dol` 1,525,696 bytes sha256 `0e4cced12be448ad7fc49e34dbdfb704c1cbc4227b392a54a860b654c29fcb61`
- **Dolphin:** props rendered; carried HUD `0/3` → `1/3` → `0/3`; spark burst visible on stoke; no crash
- **Active blocker:** none

## Decisions & Constraints
- Pickup/stoke range boundaries inclusive (`dist² <= range²`); pickup nearest active prop, lowest index wins ties
- Stoke fuel rule: branch (kind 0) → `stoke_min` (+15), log (kind 1) → `stoke_max` (+30); clamp at `fuel_max`, excess discarded
- Carry stack LIFO in `GoldfishContext`; cap `min(carry_limit, MAX_CARRIED)` enforced in transitions
- A button context-sensitive: stoke near fire with carried wood, else pickup
- Spark burst seed = f(tick_index, spark_head), local `CoreRng`; no RNG state stored in Goldfish
- `carried_kinds`/`carried_count` are Goldfish (transient); never serialized

## Resume Pointer
1. Read this file and `git status -s`.
2. Commit M3 completion changes; next milestone is M4 (`specs/004-shadows-audio`).
