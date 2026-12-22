# Research: M5 — Persistence & Hardware

**Feature**: `specs/005-persistence-hw`
**Updated**: 2026-12-21

## D1. Wire Format & Endianness of `save.bin`

- **Decision**: Fixed 16-byte little-endian binary record:
  - Bytes `0..3`: ASCII magic `'N'`, `'F'`, `'W'`, `'1'` (`0x4E, 0x46, 0x57, 0x31`)
  - Bytes `4..7`: `uint32_t version` (little-endian), current value `1u`
  - Bytes `8..11`: `float best_time_sec` (IEEE-754 binary32, little-endian bit pattern)
  - Bytes `12..15`: `uint32_t crc32` (little-endian), IEEE 802.3 CRC-32 over bytes `0..11`
- **Rationale**: Nintendo Wii (`devkitPPC`, PowerPC GEKKO) is **big-endian** while macOS host test machines (`clang`, arm64/x86_64) are **little-endian**. Explicit byte-shift packing/unpacking (`write_u32_le`/`read_u32_le`, bit-copy `memcpy` between `f32` and `u32`) guarantees identical 16-byte files across host and console without UB or struct-padding assumptions.
- **Alternatives considered**:
  - Direct `memcpy` of a C struct: rejected (endianness mismatch, potential padding/alignment differences).
  - Big-endian wire order: equally valid technically, but little-endian matches common inspection tools and avoids surprises on host; either works as long as explicit byte packing is used.

## D2. Checksum Algorithm

- **Decision**: Standard IEEE 802.3 CRC-32 (reflected polynomial `0xEDB88320u`, initial value `0xFFFFFFFFu`, final XOR `0xFFFFFFFFu`) implemented as a pure bitwise loop in `src/core/save_codec.c`.
- **Rationale**: Zero static lookup-table bloat (1 KB saved), zero external dependencies, well-known standard check vector (`crc32("123456789", 9) == 0xCBF43926u`), negligible cost on a 12-byte payload (96 loop iterations).
- **Alternatives considered**:
  - 256-entry lookup table: faster for megabytes, unnecessary for 12 bytes.
  - zlib `crc32()`: pulls zlib into `src/core/`, violating Constitution II (host tests must have zero dependencies beyond clang + libc).

## D3. Save File Path Spelling (`nightfire_wii`)

- **Decision**: Use `sd:/apps/nightfire_wii/save.bin` (underscore) in `PLATFORM_SAVE_PATH`.
- **Rationale**: `.spec/prd.md` §6, `AGENTS.md` §6, `.agents/rules/wii-hardware.md` §6, and `Makefile` (`TARGET := nightfire_wii`) all specify `nightfire_wii`. The original `spec.md` used `nightfire-wii` (hyphen); it has been corrected to the underscore spelling so spec, plan, contract, and implementation agree.
- **Alternatives considered**:
  - Keep hyphen in spec and document deviation only in plan: rejected; leaving the spec inconsistent creates recurring confusion. The spec was updated during this refresh.

## D4. Validation Order & Float Edge Cases

- **Decision**: `save_decode_best_time()` validates in this order:
  1. `buf == NULL || out_best_time_sec == NULL` → `SAVE_ERR_NULL_ARG`
  2. `len != SAVE_BIN_SIZE` (rejects both truncated `< 16` and oversized `> 16`) → `SAVE_ERR_BAD_SIZE`
  3. Bytes `0..3` != `"NFW1"` → `SAVE_ERR_BAD_MAGIC`
  4. LE `u32` at offset `4` != `SAVE_FORMAT_VERSION` (`1u`) → `SAVE_ERR_BAD_VERSION`
  5. LE `u32` at offset `12` != `save_crc32(buf, 12)` → `SAVE_ERR_BAD_CRC`
  6. Decoded `f32` at offset `8` is not finite (`NaN`/`±Inf`) or `< 0.0f` → `SAVE_ERR_BAD_VALUE`
  7. Canonicalize `-0.0f` to `+0.0f`.
- **Rationale**: Checking magic and version before CRC produces actionable status codes for bad-magic and future-version files even when a test builds a valid-CRC v2 buffer; CRC still catches any corruption of the payload or checksum bytes; float validation prevents poisoning `ElephantState.best_time_sec` with `NaN`, `Inf`, or negative records.
- **Alternatives considered**:
  - Checking CRC before magic/version: would collapse single-byte magic/version corruption tests into `SAVE_ERR_BAD_CRC`, obscuring diagnostics.

## D5. Elephant-Goldfish Isolation

- **Decision**: `src/core/save_codec.h` includes `elephant_state.h` only (never `goldfish_ctx.h`). The only persisted field is `ElephantState.best_time_sec`.
- **Rationale**: Matches Constitution I and the hard rule that `GoldfishContext` must never be persisted. Session-scoped derived state remains in `GoldfishContext` and is never serialized.
- **Alternatives considered**:
  - Adding a `save_loaded` flag inside `ElephantState` or `GoldfishContext`: rejected; status is returned directly from functions and no extra persistent state is needed.

## D6. Host Test Registration

- **Decision**: `tests/test_save_codec.c` exposes `void nf_suite_save_codec_run(void);`, called directly from `tests/test_main.c`.
- **Rationale**: The lane initially used a host-only `__attribute__((constructor))` hook to avoid touching `tests/test_main.c` while M5 developed in parallel. After the M5 merge/integration commit (`cc28138`), the constructor was removed and the suite is registered directly like every other milestone suite. Current host suite runs 124 tests total, including 16 M5 tests.
- **Alternatives considered**:
  - Keep constructor hook: rejected after integration; direct registration is explicit, portable, and matches the rest of the harness.

## D7. Platform SD Adapter Strategy

- **Decision**: Thin C11 module `src/platform/platform_save.h/.c` using `libfat` (`fatInitDefault()`), POSIX `mkdir()` for `sd:/apps` and `sd:/apps/nightfire_wii`, and standard `fopen`/`fread`/`fwrite`/`fflush`/`fclose` with zero heap allocation and no log spam.
- **Rationale**: Mirrors `platform_input.h/.c` and `platform_render.h/.c` in `src/platform/`. Calling `save_commit_best()` before writing guarantees RAM-only fallback when SD is absent, full, or write-protected. Reading `SAVE_BIN_SIZE + 1` bytes detects oversized files cleanly without calling `fseek`/`ftell` or dynamic allocation.
- **Alternatives considered**:
  - Temp-file + rename atomic swap: `libfat` `rename()` behavior across SD cards can fail if destination exists and leaves stale `.tmp` files; spec edge case notes single 16-byte write + CRC32 validation on boot is sufficient.

## D8. Nunchuk Deadzone Verification

- **Decision**: Keep `BalanceConfig.analog_deadzone = 0.15f` as the single source of truth (implemented in `src/core/balance_config.h`, `src/core/elephant_state.c`, and applied in `src/core/sim.c`). Host boundary tests in `tests/test_save_codec.c` cover rest, sub-threshold drift, exact threshold `0.15f`, just above threshold, negative drift, diagonal magnitude near `0.15f`, and proportional response. Hardware tuning steps are documented in `quickstart.md`.
- **Rationale**: Directly verifies FR-034 and FR-035 on host; real hardware sign-off remains a manual check on physical Wii + Nunchuk.

## D9. Boot/Session Integration and Manual Hardware Sign-Off

- **Decision**: `src/platform/main.c` calls `platform_save_init()` and `platform_save_load(&g_elephant)` once after `elephant_state_init`/`prop_scatter_apply`/`goldfish_ctx_init`, and calls `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` once when `campfire_fuel <= 0.0f` (guarded by `over_committed`). HUD display needs no M5 code change: `hud_snapshot_build_gc()` already formats `ElephantState.best_time_sec` as `Best: MM:SS` or `Best: --:--`.
- **Rationale**: Matches PRD §2 step 6 (round ends when fuel <= 0) and FR-030/031/032. Keeps persistence off the 60 Hz hot path and avoids duplicate saves after session end.
- **Hardware verification boundary**: Host tests and Dolphin virtual-SD checks are complete; real Wii checks (wiiload transfer/boot, real SD power-cycle save/reload, Nunchuk deadzone drift/feel, `aesnd` playback, and whether the earlier Dolphin `.bss`-store/GX regression reproduces on hardware) require a physical console and are documented as manual steps in `quickstart.md`.
- **Alternatives considered**:
  - Saving on `session_over` contact latch instead of fuel `<= 0`: rejected because PRD §2 defines the round as over when fuel reaches `0.0f`; the contact latch can occur later or never if fuel is restored.
  - Saving every frame while fuel is 0: rejected; single `over_committed` latch prevents repeated SD writes.
