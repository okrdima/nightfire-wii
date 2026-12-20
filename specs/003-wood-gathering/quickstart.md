# Quickstart: M3 — Seeded Prop Scattering Validation Guide

**Feature**: `003-wood-gathering` (lane: `feat/m3-scatter`) | **Date**: 2026-12-19

This guide validates the scatter deliverables (US1: FR-015, FR-016-intent,
FR-020/FR-021 scatter slice). It contains no implementation code — only the
commands and expected observations that prove each requirement. Run from the
repository root. Scope note: US2 (carry/stoke) and US3 (sparks) are deferred
to follow-up lanes (see [plan.md](./plan.md) §Spec Deviations) and have no
validation steps here.

## Prerequisites

| Need | Check | Used by |
|---|---|---|
| Xcode command line tools (clang) | `clang --version` | `make test`, `make check-boundary` |
| devkitPro + devkitPPC (`/opt/devkitpro`) | `echo $DEVKITPPC` / `ls /opt/devkitpro` | `make all` only (optional here) |

Host tests require **only** clang (Constitution II).

---

## V1. Host tests build & pass with zero devkitPro (FR-020)

Simulate a devkitPro-free machine:

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

**Expected**:
- Compiles `src/core/*.c` (now including `prop_scatter.c`) + `tests/*.c`
  with native clang, `-Werror`, no devkitpro include paths.
- The `egm state` suite gains the **prop scattering** section (9 tests) and
  the `determinism` suite gains the scatter determinism tests (4 tests);
  every M1 test still passes unchanged.
- Exit code 0; the summary line reports the new total test count.

## V2. Boundary guards stay green (Constitution II)

```sh
make check-boundary
```

**Expected**: exit 0, `check-boundary: PASS (3/3 guards)` — no hardware
headers in `src/core/`, no heap calls in core/platform, no `rand`/`time`/
clock sources in core (the scatter module uses the seeded `CoreRng` only).

## V3. Seeded determinism (FR-015, SC-009)

Covered by the host suites (no manual step needed), but to observe it:

```sh
env -u DEVKITPPC -u DEVKITPRO make test 2>&1 | grep -i scatter
```

**Expected** (test names from [data-model.md](./data-model.md) §7):
- `test_scatter_same_seed_bit_identical` PASS — two generations from one
  seed are `memcmp` bit-identical.
- `test_scatter_100_runs_bit_identical` PASS — 100 generations of one seed,
  every one bit-identical to the first (SC-009's 100-run clause).
- `test_scatter_distinct_seeds_differ` PASS — seeds `0`, `UINT32_MAX`, and
  `0x12345678` produce pairwise different layouts (acceptance scenario 2).
- `test_scatter_seed_edge_cases_non_degenerate` PASS — seeds `0` and
  `UINT32_MAX` place the full default count (spec edge case: seed 0 valid).

## V4. Geometry & economy rules (FR-015/FR-016, acceptance scenarios 1 & 3)

Also host-covered; grep to observe:

```sh
env -u DEVKITPPC -u DEVKITPRO make test 2>&1 | grep -iE "scatter_(positions|minimum|count|capacity|tail|kind|apply|config|custom)"
```

**Expected**: all PASS —
- every prop inside the 60×60 clearing (`|x|,|z| ≤ 30`) and outside the
  campfire exclusion disc (`x²+z² ≥ 4.0²`, boundary-inclusive);
- pairwise spacing `≥ 2.0`; default count `== 32` with `active == 1`,
  `kind ∈ {0,1}`;
- `prop_count > MAX_PROPS` clamps to 64 with no out-of-bounds write (canary
  word intact);
- props below the count are entirely zeroed;
- `log_fraction` 0.0/1.0 extremes yield all-branch/all-log kinds;
- `prop_scatter_apply` mutates **only** `static_props` and is idempotent.

## V5. Wii binary still builds (regression, optional without devkitPro)

```sh
make all && ls -la build/nightfire_wii.dol
```

**Expected**: exit 0; the new `src/core/prop_scatter.c` is picked up by the
Makefile wildcard and cross-compiles cleanly. On `master` the session-start
wiring is integrated (`prop_scatter_apply(&g_elephant)` right after
`elephant_state_init`), so the layout is live on Wii/Dolphin. Props are not
rendered yet (platform rendering is a follow-up); SC-009 determinism is proven
by the host suite.

## V6. EGM review (Constitution I — inspection)

```sh
grep -n "static_props" src/core/prop_scatter.c
```

**Expected**: `static_props` is written only via `prop_scatter_apply` →
`prop_scatter_generate` (pure functions of their arguments); no other core
or platform file writes `static_props`; no Goldfish field is touched.

---

## Sign-off checklist

- [ ] V1: `env -u DEVKITPPC -u DEVKITPRO make test` — all tests pass (M1 + 13 new)
- [ ] V2: `make check-boundary` — PASS (3/3)
- [ ] V3: scatter determinism tests green (FR-015, SC-009)
- [ ] V4: geometry/count/capacity/purity tests green (FR-015/016-intent)
- [ ] V5: `make all` green when devkitPro is available (no M1 regression)
- [ ] V6: writer-map inspection confirms Constitution I
- [ ] Deviations (FR-016 tunables source, US2/US3 deferral) recorded in
      [plan.md](./plan.md) and reported at lane hand-off

---

## Post-Merge Verification Evidence (2026-12-20, master)

- **Merged:** `feat/m3-scatter` @ `c27fb14` (clean auto-merge; M2 edits to the
  same two test files were preserved). No frozen/shared file was touched by
  the lane.
- **Post-merge wiring:** `src/platform/main.c` calls `prop_scatter_apply(&g_elephant)`
  once after `elephant_state_init()` (per `contracts/platform-interface.md`).
- **Host suite:** `env -u DEVKITPPC -u DEVKITPRO make test` → **83 test(s) run,
  0 failed, 0 assertion failure(s)** (70 pre-M3 + 13 scatter tests).
  `make check-boundary` → `PASS (3/3 guards)`.
- **Wii build:** `make clean && make all` → 0 warnings; `.dol` builds with
  `prop_scatter.c` linked in.
- **Dolphin:** build boots and runs normally with the scatter applied at
  session start; props are not yet rendered (platform follow-up), so the
  layout itself is verified by the host determinism suite (SC-009) rather
  than visually.
- **US1 merge scope:** the lane commit delivered US1 only (FR-015, FR-016
  intent via `ScatterConfig`, FR-020/FR-021 scatter slice).

## Post-merge completion on master (2026-12-20)

- **FR-016 resolved:** scatter tunables folded into `BalanceConfig`
  (`prop_count`, `prop_min_spacing`, `prop_exclusion_radius`,
  `prop_log_fraction`, `prop_max_attempts`); `ScatterConfig` removed; US1
  layout unchanged.
- **US2 implemented:** `src/core/wood_gathering.h/.c` — nearest-prop pickup
  (inclusive range), carry cap `3` enforced in transitions, branch +15 / log
  +30 stoke clamped at 100, A-button context action wired in `sim_tick`,
  carry speed penalty. Carry stack lives in `GoldfishContext` (`MAX_CARRIED=8`,
  `carried_count`).
- **US3 implemented:** `src/core/spark.h/.c` — deterministic 16-particle
  burst, lifetimes 0.25–0.60 s, gravity update, ring-pool wrap at
  `MAX_PARTICLES=128`; Goldfish-only writes.
- **Platform:** props and sparks rendered as low-poly cubes; bottom-left
  carried HUD `C/L`.
- **Host suite:** `env -u DEVKITPPC -u DEVKITPRO make test` → **102 test(s)
  run, 0 failed, 0 assertion failure(s)** (83 post-US1 + 19 in
  `tests/test_wood_gathering.c`). `make check-boundary` → `PASS (3/3 guards)`.
- **Wii build:** `make clean && make all` → 0 warnings; `.dol` 1,525,696 bytes
  sha256 `0e4cced12be448ad7fc49e34dbdfb704c1cbc4227b392a54a860b654c29fcb61`.
- **Dolphin:** boot frame shows scattered branch/log props and `0/3` carried
  HUD; scripted pickup shows `1/3`; stoke shows a visible warm spark burst at
  the campfire and returns carried to `0/3`, with fuel/light refreshed in the
  same tick. No crash, no GX FIFO corruption. (The input script was a
  temporary verification patch, reverted before the final build.)
- **Coverage:** FR-015/016/017/018/019/020/021 and SC-009/010/011 covered by
  host tests; SC-012 spark visibility verified in Dolphin (60 fps target
  preserved by the low-poly cube count).
