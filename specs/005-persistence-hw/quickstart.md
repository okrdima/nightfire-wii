# Quickstart & Validation Guide: M5 — Persistence & Hardware

**Feature**: `specs/005-persistence-hw`
**Updated**: 2026-12-21

## Prerequisites

- **Host tests**: macOS Xcode command line tools (`clang`, `make`). No devkitPro required.
- **Wii build & deploy**: `devkitPro` (`DEVKITPRO=/opt/devkitpro`, `DEVKITPPC=/opt/devkitpro/devkitPPC`), `wiiload` (bundled under `$DEVKITPRO/tools/bin/wiiload`), and either a real Nintendo Wii running Homebrew Channel or Dolphin emulator.

## V1. Host Unit Tests & Boundary Guards

```sh
env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary
```

**Expected**:
- All suites (M1–M4 + M5 save codec & deadzone — **124 tests total**, including 16 M5 tests) pass with 0 failures and 0 assertion failures.
- `check-boundary: PASS (3/3 guards)` (no hardware headers in `src/core/`, no heap calls in `src/core/` or `src/platform/`, no nondeterministic calls in `src/core/`).
- Completes in under 10 seconds (SC-021).

Covered behaviors (FR-029…FR-035):
- Exact 16-byte little-endian layout (`"NFW1"`, version `1u`, IEEE-754 `f32`, IEEE CRC-32 over `[0..11]`).
- Standard CRC-32 vector check (`"123456789"` → `0xCBF43926`).
- Encode/decode round-trips (`0.0f`, `-0.0f` canonicalized to `+0.0f`, typical times, large values).
- Rejection of `NULL`, truncated (`< 16`), oversized (`> 16`), bad magic, bad/future version (including valid-CRC v2), CRC mismatch (payload flip & checksum flip), and invalid floats (`NaN`, `+Inf`, `-Inf`, negative).
- `save_commit_best` strict `>` semantics (equal and worse do not overwrite; valid higher time updates).
- `ElephantState` helper round-trip with `best_time_sec` isolated from other fields and `GoldfishContext`.
- Deadzone boundary behavior at `BalanceConfig.analog_deadzone` (`0.15f`): rest, below threshold, exact threshold, just above threshold, negative drift, diagonal near threshold, proportional movement.

## V2. Wii Build & `wiiload` Deployment Workflow (FR-033, SC-019)

1. Set environment variables:
   ```sh
   export DEVKITPRO=/opt/devkitpro
   export DEVKITPPC=/opt/devkitpro/devkitPPC
   export PATH="$DEVKITPRO/tools/bin:$PATH"
   ```
2. Build the `.dol` and `.elf`:
   ```sh
   make clean && make all
   ```
   **Expected**: `build/nightfire_wii.dol` and `build/nightfire_wii.elf` produced with exit status 0.
3. **Option A — Deploy to real Wii via Homebrew Channel (`wiiload`)**:
   - Launch Homebrew Channel on Wii; note its IP address (press Home → bottom-left IP).
   - Send the binary over the LAN:
     ```sh
     export WIILOAD=tcp:<WII_IP>
     wiiload build/nightfire_wii.dol
     ```
   - Alternatively pass the IP directly if supported by your `wiiload` version, or copy `build/nightfire_wii.dol` to `sd:/apps/nightfire_wii/boot.dol`.
   - **Expected**: Homebrew Channel displays transfer progress and boots Night Fire Wii to the playable scene without platform errors.
4. **Option B — Boot in Dolphin Emulator (secondary check)**:
   ```sh
   open -a Dolphin build/nightfire_wii.dol
   # or CLI:
   dolphin-emu -b -e build/nightfire_wii.dol
   ```
   **Expected**: Scene renders at 60 Hz with no crash or error spam.

## V3. SD Persistence Hardware Check (FR-030, FR-031, SC-017, SC-018)

*Post-merge integration on `master`:* `src/platform/main.c` calls `platform_save_init()` + `platform_save_load(&g_elephant)` at boot and `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` once when the campfire reaches `0`; `tests/test_main.c` calls `nf_suite_save_codec_run()` directly (the lane's constructor hook was removed).

1. **First run (no save file)**: Delete `sd:/apps/nightfire_wii/save.bin` if present. Boot, play past `00:05`, let the campfire reach `0`. Confirm `sd:/apps/nightfire_wii/save.bin` is created and is exactly `16` bytes (`xxd` check: starts with `4e46 5731 0100 0000`).
2. **Power cycle reload**: Reboot the game. Confirm HUD shows the saved `Best: MM:SS`.
3. **Non-overwrite check**: End a session earlier than the record. Confirm file bytes/timestamp are not overwritten with the worse time.
4. **Corruption resilience**: Flip a byte in `save.bin`, replace magic with `"XXXX"`, or remove the SD card. Confirm the game boots normally into RAM-only mode with no crash and no repeated error spam.

## V4. Nunchuk Deadzone Hardware Verification (FR-034, SC-020)

1. Confirm single source of truth: `BalanceConfig.analog_deadzone == 0.15f` in `src/core/balance_config.h` and `src/core/elephant_state.c`, applied in `src/core/sim.c` (never hardcoded in `src/platform/platform_input.c`).
2. On real Wii hardware with Wiimote + Nunchuk connected:
   - Leave the Nunchuk stick untouched for 10 seconds across multiple resting orientations. **Expected**: zero player drift.
   - Gently push the stick past ~15% deflection in cardinal and diagonal directions. **Expected**: smooth, immediate proportional response with no dead stall after crossing threshold.
   - Unplug the Nunchuk mid-session. **Expected**: player stops moving; no crash (handled by `platform_input.c`).
3. If hardware drift exceeds `0.15f` on worn controllers, measure raw `(pos - center) / 128.0f` and tune `BalanceConfig.analog_deadzone` in a follow-up balance PR.

### Optional input diagnostic overlay

If movement appears unresponsive during hardware/Dolphin testing, build the diagnostic variant and read the on-screen WPAD overlay:

```sh
make debug
# deploy build-debug/nightfire_wii_debug.dol
```

The overlay shows WPAD status, extension type, raw/centered Nunchuk stick values, normalized move vector, held buttons, and IR validity. It is platform-only and excluded from the shipping build.

## V5. Real-Wii Hardware Sign-Off Checklist (Pending)

Run on a physical Wii + Nunchuk after deploying `build/nightfire_wii.dol`:

- [ ] `wiiload` transfer and boot reaches playable scene with no platform errors (V2).
- [ ] Save file created on real SD, survives full power cycle, and reloads as `Best: MM:SS` (V3 / SC-017).
- [ ] Worse/equal session does not overwrite record; corrupt/missing SD degrades gracefully (V3 / SC-018).
- [ ] Nunchuk rest produces zero drift and slow intentional movement responds past `0.15f` (V4 / SC-020).
- [ ] Confirm `aesnd` audio playback works on real hardware.
- [ ] Check whether the earlier Dolphin `.bss`-store/GX regression reproduces on real hardware (see `PROGRESS.md`).

---

## Verification Evidence

### Host re-check (2026-12-21, `master`)

- `env -u DEVKITPPC -u DEVKITPRO make test` → **124 test(s) run, 0 failed, 0 assertion failure(s)** (all M1–M4 suites + 16 M5 tests).
- `make check-boundary` → **PASS (3/3 guards)**.

### Post-merge Dolphin evidence (2026-12-19, `master`)

- **Host suite (at that time):** 70 test(s) run, 0 failed, 0 assertion failure(s) (M1 + M2 + 16 M5 tests). `make check-boundary` → `PASS (3/3 guards)`.
- **Wii build:** `make clean && make all` → 0 warnings; `platform_save.c` links against `-lfat` already present in `Makefile` (no Makefile change needed).
- **Dolphin persistence (virtual SD, `WiiSD.raw`):**
  - Save write: after the round ends (`0 / 100`), `sd:/apps/nightfire_wii/save.bin` is created (16 bytes: `4e465731 01000000 <f32 LE> <crc32 LE>`, CRC matches host `zlib.crc32(bytes[0..11])`).
  - Boot reload: a fresh Dolphin run shows `Best: 00:51` on the HUD at `00:03` / fuel `96 / 100` (loaded from SD into `ElephantState.best_time_sec`).
  - Corrupt save (magic byte flipped): boots normally with `Best: --:--`, no crash or error spam.
  - Missing SD (`WiiSDCard = False`): boots normally with `Best: --:--`, no crash or error spam.
  - In-session commit: at fuel `0 / 100` the HUD updates to `Best: 00:46` immediately (RAM record updated even if SD write path degrades).
  - Note: Dolphin's `SDIOSlot0` keeps the final small write in its host `FILE*` buffer until further SD I/O or normal emulator exit; the test above forced a flush with a scratch repeat-save build (reverted) before checking the image. On real libfat/hardware `fflush` + `fclose` write through.
- **Real Wii + Nunchuk hardware (V2/V4):** not executable in this environment (no physical console/controller); host deadzone suite covers the 0.15f boundary math, and the manual steps above remain the hardware sign-off checklist.
