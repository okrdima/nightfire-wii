# Quickstart: M1 — Engine Skeleton Validation Guide

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18

This guide validates the M1 deliverables **once implemented** (Phase 2+). It contains no
implementation code — only the commands and expected observations that prove each spec
requirement. Run from the repository root.

## Prerequisites

| Need | Check | Used by |
|---|---|---|
| Xcode command line tools (clang) | `clang --version` | `make test`, `make check-boundary` |
| devkitPro + devkitPPC (`/opt/devkitpro`) | `echo $DEVKITPPC` / `ls /opt/devkitpro` | `make all` only |

Host tests require **only** clang (Constitution: host tests must not need devkitPro).

---

## V1. Wii binary builds (FR-001)

```sh
make clean && make all
```

**Expected**: exit 0; `build/nightfire_wii.dol` exists.

```sh
ls -la build/nightfire_wii.dol
```

## V2. Host tests build & pass with zero devkitPro (FR-002, SC-001)

Simulate a devkitPro-free machine:

```sh
env -u DEVKITPPC make test
```

**Expected**:
- Compiles `src/core/*.c` + `tests/*.c` with native clang, **no** devkitpro include paths.
- Runner prints the number of tests executed, all pass.
- Exit code 0; total wall time well under 10 s (`time env -u DEVKITPPC make test`).

## V3. Boundary is enforced, not just documented (FR-003)

```sh
make check-boundary
```

**Expected**: exit 0 with all three guards passing (no hardware headers in `src/core/`, no
heap calls, no clock/rand in core).

Negative test — prove the build actually fails on a violation:

```sh
# temporary probe (revert after)
echo '#include <gccore.h>' >> src/core/probe_check.txt 2>/dev/null
printf '#include <gccore.h>\n' > /tmp/boundary_probe.c
# compile the probe with the host flag set from the test target:
clang -std=c11 -Isrc -Isrc/core -c /tmp/boundary_probe.c -o /dev/null
```

**Expected**: fatal `file not found` for `gccore.h` — the host toolchain has no devkitpro
headers, so the boundary is enforced by construction. (`make check-boundary` also flags it
if the include ever lands in a real core file.)

## V4. Determinism: two runs, bit-identical (SC-003)

Covered by the host test suite:

```sh
make test   # includes the 2x 3,600-tick memcmp determinism test
```

**Expected**: determinism suite passes — two `ElephantState`+`GoldfishContext` pairs given
identical seed and scripted inputs are `memcmp`-equal after 3,600 ticks.

## V5. Runs on Wii hardware / Dolphin (SC-002, FR-006)

```sh
make all
# copy build/nightfire_wii.dol to SD (apps/nightfire/) or open in Dolphin:
dolphin-emu -b -e build/nightfire_wii.dol   # or GUI open
```

**Expected observations** (spec acceptance scenario US1):
- GRRLIB 3D scene boots: dark background, 60×60 ground plane, player cube at origin.
- Nunchuk stick moves the cube on the XZ plane only; stick near rest (< 0.15 magnitude)
  produces no movement (deadzone).
- Cube never leaves the clearing (position clamp ±30).
- Wiimote IR (if sensor bar / emulated IR present) rotates/aims the player cube.
- Frame rate steady at ~60 fps (Dolphin: show FPS; hardware: smooth motion).
- Home button exits cleanly to the Homebrew Channel / Dolphin.

**Edge cases to exercise**:
- Disconnect/omit Nunchuk (Dolphin: set Wiimote only): game keeps running, cube idle, no
  crash or hang.
- IR lost: aim stops updating; movement unaffected.

## V6. EGM state separation review (FR-004, FR-005 — inspection)

```sh
# Goldfish context has no persistence-facing fields:
grep -n "best_time\|seed\|fuel" src/core/goldfish_ctx.h   # expect: no hits
# ElephantState is only mutated through its API:
grep -rn "elephant\." src/platform/ | grep -v "elephant_state_"   # expect: no direct field writes
```

**Expected**: no serialization of `GoldfishContext` anywhere; platform code never assigns
`ElephantState` fields directly (only via `elephant_state_init` / `elephant_state_tick`).

---

## Sign-off checklist

- [ ] V1: `.dol` builds (FR-001)
- [ ] V2: host tests pass without devkitPro, <10 s, count reported (FR-002, SC-001)
- [ ] V3: boundary violation fails loudly (FR-003)
- [ ] V4: bit-identical 3,600-tick runs (SC-003)
- [ ] V5: scene renders ~60 fps with cube movement + deadzone + clamp (SC-002, FR-006, FR-007)
- [ ] V6: EGM separation verified by inspection (FR-004, FR-005)

All six green ⇒ M1 acceptance criteria met; proceed to M2 (fuel gameplay).