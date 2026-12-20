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
- **Spec coverage note:** this merge delivers **US1 only** (FR-015, FR-016
  intent via `ScatterConfig`, FR-020/FR-021 scatter slice). US2 (FR-017/018,
  SC-010/011) and US3 (FR-019, SC-012) remain **unimplemented**; the lane
  deferred them because the wiring files were read-only. They now need a
  follow-up lane on `master` (shared files are editable there).
