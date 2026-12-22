# Core API Contract: `src/core/save_codec.h`

Pure C11, zero hardware headers, zero heap allocation, zero globals. Compiles cleanly under native macOS `clang` and `devkitPPC`. Never includes `goldfish_ctx.h`.

> **Implementation status (2026-12-21):** implemented in `src/core/save_codec.c` and verified by `tests/test_save_codec.c` (16 M5 host tests, all passing).

## Constants

```c
#define SAVE_BIN_SIZE       16u
#define SAVE_MAGIC_LEN      4u
#define SAVE_VERSION_OFFSET 4u
#define SAVE_BEST_OFFSET    8u
#define SAVE_CRC_OFFSET     12u
#define SAVE_FORMAT_VERSION 1u
#define SAVE_MAGIC_BYTES    "NFW1"
```

## Types

```c
typedef enum SaveStatus {
    SAVE_OK = 0,
    SAVE_ERR_NULL_ARG,
    SAVE_ERR_BAD_SIZE,
    SAVE_ERR_BAD_MAGIC,
    SAVE_ERR_BAD_VERSION,
    SAVE_ERR_BAD_CRC,
    SAVE_ERR_BAD_VALUE,
    SAVE_ERR_NOT_BETTER,
    SAVE_ERR_NO_SD,
    SAVE_ERR_IO
} SaveStatus;
```

## Functions

### `u32 save_crc32(const u8 *data, size_t len);`
- Pure IEEE 802.3 CRC-32 (`0xEDB88320u`, init `0xFFFFFFFFu`, xorout `0xFFFFFFFFu`).
- If `data == NULL || len == 0u`, returns `0u`.

### `SaveStatus save_encode_best_time(f32 best_time_sec, u8 out_buf[SAVE_BIN_SIZE]);`
- Rejects `NULL`, `NaN`, `±Inf`, or `< 0.0f` without modifying `out_buf` (on non-NULL `out_buf` zeroing is not required on error).
- Canonicalizes `-0.0f` to `+0.0f`.
- Packs `"NFW1"`, `SAVE_FORMAT_VERSION` (LE `u32`), `best_time_sec` (LE IEEE-754 `f32`), and `save_crc32(out_buf, 12)` (LE `u32`).

### `SaveStatus save_decode_best_time(const u8 *buf, size_t len, f32 *out_best_time_sec);`
- Checks in order: null args → exact size `16` → magic `"NFW1"` → version `1u` → CRC-32 over `[0..11]` → finite and `>= 0.0f`.
- On any failure, does **not** modify `*out_best_time_sec`.
- Canonicalizes `-0.0f` to `+0.0f`.

### `bool save_commit_best(ElephantState *es, f32 candidate_sec);`
- Returns `true` and sets `es->best_time_sec = candidate_sec` iff `es != NULL`, `isfinite(candidate_sec)`, `candidate_sec >= 0.0f`, and `candidate_sec > es->best_time_sec`.
- Otherwise leaves `es` unchanged and returns `false`.

### `SaveStatus save_encode_from_elephant(const ElephantState *es, u8 out_buf[SAVE_BIN_SIZE]);`
- Returns `SAVE_ERR_NULL_ARG` if `es == NULL || out_buf == NULL`.
- Delegates strictly to `save_encode_best_time(es->best_time_sec, out_buf)`. Only `ElephantState.best_time_sec` is serialized.

### `SaveStatus save_decode_into_elephant(ElephantState *es, const u8 *buf, size_t len);`
- Returns `SAVE_ERR_NULL_ARG` if `es == NULL`.
- Decodes via `save_decode_best_time(buf, len, &loaded)`.
- On `SAVE_OK`, sets `es->best_time_sec = loaded`. On any error, leaves `es` unchanged.

### `const char *save_status_str(SaveStatus status);`
- Returns a static human-readable label for diagnostics (never `NULL`).
