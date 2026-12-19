# Platform Interface Contract: `src/platform/platform_save.h`

Thin Wii SD/FAT adapter wrapping `src/core/save_codec.h`. All hardware/filesystem I/O lives in `src/platform/platform_save.c`. Zero heap allocation; silent RAM-only degradation when SD is absent, full, or write-protected.

## Path Constant

```c
#define PLATFORM_SAVE_DIR_ROOT "sd:/apps"
#define PLATFORM_SAVE_DIR_APP  "sd:/apps/nightfire_wii"
#define PLATFORM_SAVE_PATH     "sd:/apps/nightfire_wii/save.bin"
```

> **Path note**: Uses `nightfire_wii` (underscore) to match `.spec/prd.md` §6, `AGENTS.md` §6, `.agents/rules/wii-hardware.md` §6, and `Makefile` `TARGET := nightfire_wii` (see `research.md` D3). `specs/005-persistence-hw/spec.md` writes `nightfire-wii` (hyphen).

## Functions

### `bool platform_save_init(void);`
- Calls `fatInitDefault()` once to mount the SD card.
- Tracks mounted state in a file-local static `bool`.
- Returns `true` if SD is mounted, `false` otherwise (never crashes or spams logs).

### `bool platform_save_is_ready(void);`
- Returns whether `platform_save_init()` succeeded.

### `SaveStatus platform_save_load(ElephantState *es);`
- If `es == NULL`, returns `SAVE_ERR_NULL_ARG`.
- If SD is not ready, returns `SAVE_ERR_NO_SD` (leaves `es` unchanged).
- Opens `PLATFORM_SAVE_PATH` (`"rb"`), reads up to `SAVE_BIN_SIZE + 1` bytes into a stack buffer (detecting oversized files), closes file, and delegates to `save_decode_into_elephant(es, buf, bytes_read)`.
- If missing or unreadable, returns `SAVE_ERR_IO` and leaves `es` unchanged.

### `SaveStatus platform_save_save_if_best(ElephantState *es, f32 candidate_sec);`
- If `es == NULL`, returns `SAVE_ERR_NULL_ARG`.
- Calls `save_commit_best(es, candidate_sec)`. If `false`, returns `SAVE_ERR_NOT_BETTER` without touching SD.
- Encodes via `save_encode_from_elephant(es, buf)`. On error, returns that status.
- If SD is not ready, returns `SAVE_ERR_NO_SD` (RAM record in `es->best_time_sec` remains updated).
- Ensures `PLATFORM_SAVE_DIR_ROOT` and `PLATFORM_SAVE_DIR_APP` exist (`mkdir(..., 0755)`, ignoring `EEXIST`).
- Opens `PLATFORM_SAVE_PATH` (`"wb"`), writes exactly `SAVE_BIN_SIZE` bytes in one `fwrite`, flushes, and closes. Returns `SAVE_ERR_IO` on any I/O error (RAM record still intact) or `SAVE_OK` on success.

## Integration Note (Deferred Outside M5 Lane)

> **Status (post-merge on `master`): integrated.** `main.c` now calls `platform_save_init()` + `platform_save_load(&g_elephant)` at boot and `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` once when `campfire_fuel <= 0.0f`; `tests/test_main.c` registers `nf_suite_save_codec_run()` directly.

`src/platform/main.c` is frozen on `feat/m5-save-codec` so parallel lanes merge cleanly. After merging M2–M5:
1. Call `platform_save_init()` during boot in `main.c` (before the loop, after `VIDEO_Init()`).
2. Call `platform_save_load(&g_elephant)` right after `elephant_state_init(&g_elephant, ...)`.
3. Call `platform_save_save_if_best(&g_elephant, g_elephant.session_time_sec)` when a round ends (`campfire_fuel <= 0.0f`).
