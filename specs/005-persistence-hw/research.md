# Research: M5 — Persistence & Hardware

**Feature**: `specs/005-persistence-hw`
**Date**: 2026-12-19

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

## D3. Save File Path Discrepancy (`nightfire_wii` vs `nightfire-wii`)

- **Decision**: Use `sd:/apps/nightfire_wii/save.bin` (underscore) in `PLATFORM_SAVE_PATH`.
- **Rationale**: `.spec/prd.md` §6, `AGENTS.md` §6, `.agents/rules/wii-hardware.md` §6, and `Makefile` (`TARGET := nightfire_wii`) all specify `nightfire_wii`. `specs/005-persistence-hw/spec.md` uses `nightfire-wii` (hyphen). Matching the PRD, hardware rule, and build target keeps Homebrew Channel layout consistent.
- **Deviation**: Documented in `specs/005-persistence-hw/plan.md`, `contracts/platform-interface.md`, and the lane report.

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

## D5. Elephant-Goldfish Isolation & Strict Lane Boundary

- **Decision**: `src/core/save_codec.h` includes `elephant_state.h` only (never `goldfish_ctx.h`). The only persisted field is `ElephantState.best_time_sec`.
- **Rationale**: Matches Constitution I and the hard lane rule that `GoldfishContext` must never be persisted. Frozen files (`balance_config.h`, `elephant_state.h`, `goldfish_ctx.h`, `sim.c`, `main.c`, `tests/test_main.c`, `Makefile`) are left untouched so parallel milestone lanes merge cleanly.
- **Alternatives considered**:
  - Adding a `save_loaded` flag inside `ElephantState` or `GoldfishContext`: rejected (forbidden edits, and status is returned directly from functions).

## D6. Host Test Registration Without Editing `tests/test_main.c` or `Makefile`

- **Decision**: Keep `void nf_suite_save_codec_run(void);` matching the repo's suite naming convention, and invoke it from a host-only `__attribute__((constructor))` helper inside `tests/test_save_codec.c` (guarded by `#if (defined(__clang__) || defined(__GNUC__)) && !defined(NF_DISABLE_SAVE_CODEC_AUTORUN)`).
- **Rationale**: `Makefile` already compiles `$(wildcard tests/*.c)`, and `tests/test_main.c` is frozen for this lane. The constructor ensures `make test` actually executes every M5 test, includes them in `nf_tests_run`/`nf_tests_failed`/`nf_asserts_failed`, and returns non-zero on failure. Once lanes merge, `nf_suite_save_codec_run()` can be moved to `tests/test_main.c` with `-DNF_DISABLE_SAVE_CODEC_AUTORUN` or by removing the constructor.
- **Alternatives considered**:
  - Skipping execution in `make test` and compiling a separate binary: rejected (violates "Verify before reporting: `env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary`").

## D7. Platform SD Adapter Strategy

- **Decision**: Thin C11 module `src/platform/platform_save.h/.c` using `libfat` (`fatInitDefault()`), POSIX `mkdir()` for `sd:/apps` and `sd:/apps/nightfire_wii`, and standard `fopen`/`fread`/`fwrite`/`fflush`/`fclose` with zero heap allocation and no log spam.
- **Rationale**: Mirrors `platform_input.h/.c` and `platform_render.h/.c` in `src/platform/`. Calling `save_commit_best()` before writing guarantees RAM-only fallback when SD is absent, full, or write-protected. Reading `SAVE_BIN_SIZE + 1` bytes detects oversized files cleanly without calling `fseek`/`ftell` or dynamic allocation.
- **Alternatives considered**:
  - Temp-file + rename atomic swap: `libfat` `rename()` behavior across SD cards can fail if destination exists and leaves stale `.tmp` files; spec edge case notes single 16-byte write + CRC32 validation on boot is sufficient.

## D8. Nunchuk Deadzone Verification

- **Decision**: Keep `BalanceConfig.analog_deadzone = 0.15f` as the single source of truth (already implemented in `src/core/balance_config.h`, `src/core/elephant_state.c`, and applied in `src/core/sim.c`). Add host boundary tests covering rest, sub-threshold drift, exact threshold `0.15f`, just above threshold, negative drift, diagonal magnitude near `0.15f`, and proportional response. Document hardware tuning steps in `quickstart.md`.
- **Rationale**: No edits to frozen core files needed; directly verifies FR-034 and FR-035.
