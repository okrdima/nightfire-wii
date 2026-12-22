# Data Model: M5 — Persistence & Hardware

**Feature**: `specs/005-persistence-hw`
**Updated**: 2026-12-21

## 1. Wire Format: `save.bin` (16 bytes, little-endian)

Path: `sd:/apps/nightfire_wii/save.bin`

| Offset | Size | Field | Type / Encoding | Constraints |
|--------|------|-------|-----------------|-------------|
| `0` | 4 | `magic` | ASCII bytes | Exact bytes `'N','F','W','1'` (`0x4E, 0x46, 0x57, 0x31`) |
| `4` | 4 | `version` | `u32` little-endian | Exact value `SAVE_FORMAT_VERSION` (`1u`) |
| `8` | 4 | `best_time_sec` | IEEE-754 `f32` little-endian | Finite (`!isnan && !isinf`) and `>= 0.0f`; `-0.0f` canonicalized to `+0.0f` |
| `12` | 4 | `crc32` | `u32` little-endian | IEEE 802.3 CRC-32 (`0xEDB88320u`, init/xor `0xFFFFFFFFu`) over bytes `0..11` |

Total size: `SAVE_BIN_SIZE = 16u`.
Header+payload covered by CRC: `SAVE_CRC_OFFSET = 12u` bytes (`0..11`).

## 2. EGM Classification (Constitution Principle I)

| Field / Entity | Classification | Persisted? | Notes |
|----------------|----------------|------------|-------|
| `ElephantState.best_time_sec` | **Elephant** | **Yes** | Only field written to / read from `save.bin` |
| `ElephantState.world_seed`, `session_time_sec`, `campfire_fuel`, `static_props`, `enemies`, `balance` | **Elephant** | No (M5 scope) | Session/config invariants, not part of `save.bin` v1 |
| `GoldfishContext` (entire struct) | **Goldfish** | **Never** | Transient per-tick data; `save_codec.h` does not include `goldfish_ctx.h` |
| `SaveStatus` | Transient return code | No | Pure function outcome |
| `BalanceConfig.analog_deadzone` | **Elephant** (config) | No | `0.15f`, single source of truth for core movement filter |
| `over_committed` (file-local in `main.c`) | **Goldfish** (per-session control) | No | One-shot guard so the session-end save runs at most once |

## 3. `SaveStatus` Enum

| Value | Meaning |
|-------|---------|
| `SAVE_OK` | Encode, decode, load, or save succeeded |
| `SAVE_ERR_NULL_ARG` | Required pointer argument was `NULL` |
| `SAVE_ERR_BAD_SIZE` | Input buffer length != `16` (truncated or oversized) |
| `SAVE_ERR_BAD_MAGIC` | Bytes `0..3` != `"NFW1"` |
| `SAVE_ERR_BAD_VERSION` | Version field != `1u` |
| `SAVE_ERR_BAD_CRC` | Computed CRC-32 over bytes `0..11` != stored CRC-32 |
| `SAVE_ERR_BAD_VALUE` | `best_time_sec` is `NaN`, `±Inf`, or `< 0.0f` |
| `SAVE_ERR_NOT_BETTER` | Candidate time is `<=` existing `best_time_sec` (no overwrite) |
| `SAVE_ERR_NO_SD` | `fatInitDefault()` failed or SD filesystem not initialized |
| `SAVE_ERR_IO` | Directory creation, open, read, write, flush, or close failed |

## 4. State Transitions for `best_time_sec`

1. **Boot load** (`src/platform/main.c`):
   - `platform_save_init()` mounts SD via `libfat` (failure → RAM-only mode).
   - `platform_save_load(&g_elephant)` reads bytes and runs `save_decode_into_elephant(&g_elephant, buf, n)`.
   - On `SAVE_OK`: `g_elephant.best_time_sec` is updated to the decoded value.
   - On any error: `g_elephant.best_time_sec` is unchanged (stays `0.0f` after `elephant_state_init`).
   - HUD reads `best_time_sec`: `Best: MM:SS` when `> 0.0f`, `Best: --:--` otherwise.
2. **Session end commit** (`src/platform/main.c`, once when `campfire_fuel <= 0.0f`):
   - `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` calls `save_commit_best` first.
   - `save_commit_best(&es, candidate_sec)` updates `es.best_time_sec = candidate_sec` **only if** `isfinite(candidate_sec) && candidate_sec >= 0.0f && candidate_sec > es.best_time_sec`.
   - Equal (`==`) or worse (`<`) values return `false` and perform no mutation and no disk write.
   - On a new best, the 16-byte record is encoded and written to `save.bin`. If SD write fails, the new RAM record remains valid for the current session and the HUD still updates.
