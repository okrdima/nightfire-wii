/* save_codec.h — pure C11 16-byte save.bin codec (FR-029, FR-031, M5).
 *
 * Host-testable with zero hardware headers, zero heap allocation, and zero
 * global state (Constitution I & II). Only ElephantState.best_time_sec is
 * serialized; GoldfishContext is never referenced or persisted.
 *
 * Wire layout (16 bytes, explicit little-endian for Wii BE / host LE parity):
 *   [0..3]   magic         "NFW1" (ASCII 0x4E, 0x46, 0x57, 0x31)
 *   [4..7]   version       u32 LE (SAVE_FORMAT_VERSION == 1u)
 *   [8..11]  best_time_sec IEEE-754 f32 LE (finite, >= 0.0f)
 *   [12..15] crc32         u32 LE (IEEE 802.3 CRC-32 over bytes [0..11])
 */
#ifndef NF_CORE_SAVE_CODEC_H
#define NF_CORE_SAVE_CODEC_H

#include <stdbool.h>
#include <stddef.h>

#include "core_types.h"
#include "elephant_state.h"

#define SAVE_BIN_SIZE       16u
#define SAVE_MAGIC_LEN      4u
#define SAVE_VERSION_OFFSET 4u
#define SAVE_BEST_OFFSET    8u
#define SAVE_CRC_OFFSET     12u
#define SAVE_FORMAT_VERSION 1u
#define SAVE_MAGIC_BYTES    "NFW1"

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

/* Compute IEEE 802.3 CRC-32 (poly 0xEDB88320u, init/xor 0xFFFFFFFFu).
 * Returns 0u if data is NULL or len is 0u. */
u32 save_crc32(const u8 *data, size_t len);

/* Encode a validated best time value (finite, >= 0.0f) into a 16-byte LE buffer.
 * Canonicalizes -0.0f to +0.0f. Leaves out_buf untouched on error. */
SaveStatus save_encode_best_time(f32 best_time_sec, u8 out_buf[SAVE_BIN_SIZE]);

/* Validate and decode a 16-byte buffer.
 * Checks: null args -> exact size (16) -> magic -> version -> CRC-32 ->
 * finite & non-negative value. Leaves *out_best_time_sec untouched on error. */
SaveStatus save_decode_best_time(const u8 *buf, size_t len,
                                 f32 *out_best_time_sec);

/* Update es->best_time_sec iff candidate_sec is finite, >= 0.0f, and strictly
 * greater than es->best_time_sec. Returns true iff updated. */
bool save_commit_best(ElephantState *es, f32 candidate_sec);

/* Serialize ElephantState.best_time_sec only into a 16-byte buffer. */
SaveStatus save_encode_from_elephant(const ElephantState *es,
                                     u8 out_buf[SAVE_BIN_SIZE]);

/* Validate buf and update es->best_time_sec on SAVE_OK; leaves es unchanged
 * on any error (graceful RAM-only degradation). */
SaveStatus save_decode_into_elephant(ElephantState *es, const u8 *buf,
                                     size_t len);

/* Static diagnostic label for any SaveStatus value (never NULL). */
const char *save_status_str(SaveStatus status);

#endif /* NF_CORE_SAVE_CODEC_H */
