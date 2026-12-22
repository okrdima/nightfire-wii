/* save_codec.h — pure C11 save.bin codec, v2 current + v1 legacy (M6, FR-041).
 *
 * Host-testable with zero hardware headers, zero heap allocation, and zero
 * global state (Constitution I & II). Only ElephantState.best_times[] is
 * serialized; GoldfishContext is never referenced or persisted.
 *
 * v2 wire layout (24 bytes, explicit little-endian):
 *   [0..3]   magic         "NFW2"
 *   [4..7]   version       u32 LE (SAVE_FORMAT_VERSION == 2u)
 *   [8..11]  best[Survival]  IEEE-754 f32 LE (finite, >= 0.0f)
 *   [12..15] best[Chill]     IEEE-754 f32 LE (finite, >= 0.0f)
 *   [16..19] best[Hardcore]  IEEE-754 f32 LE (finite, >= 0.0f)
 *   [20..23] crc32         u32 LE (IEEE 802.3 CRC-32 over bytes [0..19])
 *
 * v1 legacy layout (16 bytes, read-only migration):
 *   [0..3]   magic         "NFW1"
 *   [4..7]   version       u32 LE (1u)
 *   [8..11]  best_time_sec IEEE-754 f32 LE
 *   [12..15] crc32         u32 LE over bytes [0..11]
 */
#ifndef NF_CORE_SAVE_CODEC_H
#define NF_CORE_SAVE_CODEC_H

#include <stdbool.h>
#include <stddef.h>

#include "core_types.h"
#include "elephant_state.h"
#include "game_mode.h"

#define SAVE_BIN_SIZE_V1       16u
#define SAVE_BIN_SIZE          24u
#define SAVE_MAGIC_LEN         4u
#define SAVE_MAGIC_V1          "NFW1"
#define SAVE_MAGIC_BYTES       "NFW2"
#define SAVE_FORMAT_VERSION_V1 1u
#define SAVE_FORMAT_VERSION    2u
#define SAVE_VERSION_OFFSET    4u
#define SAVE_RECORDS_OFFSET    8u
#define SAVE_BEST_OFFSET       SAVE_RECORDS_OFFSET /* legacy v1 alias */
#define SAVE_CRC_OFFSET_V1     12u
#define SAVE_CRC_OFFSET        20u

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

typedef enum SaveFormat {
    SAVE_FORMAT_V1 = 1,
    SAVE_FORMAT_V2 = 2
} SaveFormat;

/* Compute IEEE 802.3 CRC-32 (poly 0xEDB88320u, init/xor 0xFFFFFFFFu).
 * Returns 0u if data is NULL or len is 0u. */
u32 save_crc32(const u8 *data, size_t len);

/* Legacy v1 helpers (16-byte "NFW1" record). save_decode_best_time keeps
 * M5's size-first validation (exact 16 -> magic -> version -> CRC -> value). */
SaveStatus save_encode_best_time(f32 best_time_sec,
                                 u8 out_buf[SAVE_BIN_SIZE_V1]);
SaveStatus save_decode_best_time(const u8 *buf, size_t len,
                                 f32 *out_best_time_sec);

/* Current v2 multi-mode helpers (24-byte "NFW2" record). */
SaveStatus save_encode_records(const f32 best_times[GAME_MODE_COUNT],
                               u8 out_buf[SAVE_BIN_SIZE]);
/* Auto-detects v1/v2; out_format may be NULL. Validation order: null args ->
 * >= 8 header bytes -> magic -> version matches magic -> exact size -> CRC ->
 * finite/non-negative values. v1 maps to {value, 0, 0}. On error leaves
 * outputs and *out_format untouched. */
SaveStatus save_decode_records(const u8 *buf, size_t len,
                               f32 out_best_times[GAME_MODE_COUNT],
                               SaveFormat *out_format);

/* v2 encode from es->best_times[0..2]. */
SaveStatus save_encode_from_elephant(const ElephantState *es,
                                     u8 out_buf[SAVE_BIN_SIZE]);
/* Auto-detect v1/v2 and assign es->best_times[] only on SAVE_OK. */
SaveStatus save_decode_into_elephant(ElephantState *es, const u8 *buf,
                                     size_t len);

/* Strict per-mode improvement: mode must be < GAME_MODE_COUNT; candidate
 * finite and >= 0; updates only best_times[mode] iff candidate > current. */
bool save_commit_best(ElephantState *es, GameMode mode, f32 candidate_sec);

/* Static diagnostic label for any SaveStatus value (never NULL). */
const char *save_status_str(SaveStatus status);

#endif /* NF_CORE_SAVE_CODEC_H */
