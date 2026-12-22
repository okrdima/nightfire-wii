/* save_codec.c — pure C11 save.bin codec implementation (M5 v1, M6 v2).
 *
 * Uses explicit little-endian byte packing so files produced on big-endian
 * Wii PowerPC (devkitPPC GEKKO) and little-endian macOS host tests are
 * byte-for-byte identical. Zero heap, zero globals, zero hardware headers.
 */
#include "save_codec.h"

#include <math.h>
#include <string.h>

static void write_u32_le(u8 *dst, u32 v) {
    dst[0] = (u8)(v & 0xFFu);
    dst[1] = (u8)((v >> 8) & 0xFFu);
    dst[2] = (u8)((v >> 16) & 0xFFu);
    dst[3] = (u8)((v >> 24) & 0xFFu);
}

static u32 read_u32_le(const u8 *src) {
    return ((u32)src[0]) |
           ((u32)src[1] << 8) |
           ((u32)src[2] << 16) |
           ((u32)src[3] << 24);
}

static void write_f32_le(u8 *dst, f32 v) {
    u32 bits = 0u;
    memcpy(&bits, &v, sizeof bits);
    write_u32_le(dst, bits);
}

static f32 read_f32_le(const u8 *src) {
    u32 bits = read_u32_le(src);
    f32 v = 0.0f;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static bool is_valid_best_time(f32 v) {
    return isfinite(v) && v >= 0.0f;
}

static f32 canonicalize_zero(f32 v) {
    return (v == 0.0f) ? 0.0f : v;
}

u32 save_crc32(const u8 *data, size_t len) {
    u32 crc = 0xFFFFFFFFu;
    size_t i;
    int bit;

    if (data == NULL || len == 0u)
        return 0u;

    for (i = 0u; i < len; i++) {
        crc ^= (u32)data[i];
        for (bit = 0; bit < 8; bit++) {
            const u32 mask = (u32)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

SaveStatus save_encode_best_time(f32 best_time_sec,
                                 u8 out_buf[SAVE_BIN_SIZE_V1]) {
    u32 crc;
    f32 clean;

    if (out_buf == NULL)
        return SAVE_ERR_NULL_ARG;
    if (!is_valid_best_time(best_time_sec))
        return SAVE_ERR_BAD_VALUE;

    clean = canonicalize_zero(best_time_sec);
    memcpy(out_buf, SAVE_MAGIC_V1, SAVE_MAGIC_LEN);
    write_u32_le(out_buf + SAVE_VERSION_OFFSET, SAVE_FORMAT_VERSION_V1);
    write_f32_le(out_buf + SAVE_BEST_OFFSET, clean);
    crc = save_crc32(out_buf, SAVE_CRC_OFFSET_V1);
    write_u32_le(out_buf + SAVE_CRC_OFFSET_V1, crc);
    return SAVE_OK;
}

SaveStatus save_decode_best_time(const u8 *buf, size_t len,
                                 f32 *out_best_time_sec) {
    u32 version;
    u32 stored_crc;
    u32 computed_crc;
    f32 value;

    if (buf == NULL || out_best_time_sec == NULL)
        return SAVE_ERR_NULL_ARG;
    if (len != SAVE_BIN_SIZE_V1)
        return SAVE_ERR_BAD_SIZE;
    if (memcmp(buf, SAVE_MAGIC_V1, SAVE_MAGIC_LEN) != 0)
        return SAVE_ERR_BAD_MAGIC;

    version = read_u32_le(buf + SAVE_VERSION_OFFSET);
    if (version != SAVE_FORMAT_VERSION_V1)
        return SAVE_ERR_BAD_VERSION;

    stored_crc = read_u32_le(buf + SAVE_CRC_OFFSET_V1);
    computed_crc = save_crc32(buf, SAVE_CRC_OFFSET_V1);
    if (stored_crc != computed_crc)
        return SAVE_ERR_BAD_CRC;

    value = read_f32_le(buf + SAVE_BEST_OFFSET);
    if (!is_valid_best_time(value))
        return SAVE_ERR_BAD_VALUE;

    *out_best_time_sec = canonicalize_zero(value);
    return SAVE_OK;
}

SaveStatus save_encode_records(const f32 best_times[GAME_MODE_COUNT],
                               u8 out_buf[SAVE_BIN_SIZE]) {
    u32 crc;

    if (best_times == NULL || out_buf == NULL)
        return SAVE_ERR_NULL_ARG;
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++) {
        if (!is_valid_best_time(best_times[i]))
            return SAVE_ERR_BAD_VALUE;
    }

    memcpy(out_buf, SAVE_MAGIC_BYTES, SAVE_MAGIC_LEN);
    write_u32_le(out_buf + SAVE_VERSION_OFFSET, SAVE_FORMAT_VERSION);
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++) {
        write_f32_le(out_buf + SAVE_RECORDS_OFFSET + 4u * i,
                     canonicalize_zero(best_times[i]));
    }
    crc = save_crc32(out_buf, SAVE_CRC_OFFSET);
    write_u32_le(out_buf + SAVE_CRC_OFFSET, crc);
    return SAVE_OK;
}

SaveStatus save_decode_records(const u8 *buf, size_t len,
                               f32 out_best_times[GAME_MODE_COUNT],
                               SaveFormat *out_format) {
    SaveFormat fmt;
    size_t expect_size;
    size_t crc_offset;
    u32 expected_version;
    u32 version;
    u32 stored_crc;
    u32 computed_crc;
    f32 loaded[GAME_MODE_COUNT];

    if (buf == NULL || out_best_times == NULL)
        return SAVE_ERR_NULL_ARG;
    if (len < 8u)
        return SAVE_ERR_BAD_SIZE;

    if (memcmp(buf, SAVE_MAGIC_V1, SAVE_MAGIC_LEN) == 0) {
        fmt = SAVE_FORMAT_V1;
        expect_size = SAVE_BIN_SIZE_V1;
        crc_offset = SAVE_CRC_OFFSET_V1;
        expected_version = SAVE_FORMAT_VERSION_V1;
    } else if (memcmp(buf, SAVE_MAGIC_BYTES, SAVE_MAGIC_LEN) == 0) {
        fmt = SAVE_FORMAT_V2;
        expect_size = SAVE_BIN_SIZE;
        crc_offset = SAVE_CRC_OFFSET;
        expected_version = SAVE_FORMAT_VERSION;
    } else {
        return SAVE_ERR_BAD_MAGIC;
    }

    version = read_u32_le(buf + SAVE_VERSION_OFFSET);
    if (version != expected_version)
        return SAVE_ERR_BAD_VERSION;
    if (len != expect_size)
        return SAVE_ERR_BAD_SIZE;

    stored_crc = read_u32_le(buf + crc_offset);
    computed_crc = save_crc32(buf, crc_offset);
    if (stored_crc != computed_crc)
        return SAVE_ERR_BAD_CRC;

    if (fmt == SAVE_FORMAT_V1) {
        loaded[0] = read_f32_le(buf + SAVE_RECORDS_OFFSET);
        loaded[1] = 0.0f;
        loaded[2] = 0.0f;
    } else {
        for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
            loaded[i] = read_f32_le(buf + SAVE_RECORDS_OFFSET + 4u * i);
    }

    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++) {
        if (!is_valid_best_time(loaded[i]))
            return SAVE_ERR_BAD_VALUE;
    }
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        out_best_times[i] = canonicalize_zero(loaded[i]);
    if (out_format != NULL)
        *out_format = fmt;
    return SAVE_OK;
}

bool save_commit_best(ElephantState *es, GameMode mode, f32 candidate_sec) {
    if (es == NULL || (u32)mode >= (u32)GAME_MODE_COUNT)
        return false;
    if (!is_valid_best_time(candidate_sec))
        return false;
    if (candidate_sec > es->best_times[(u32)mode]) {
        es->best_times[(u32)mode] = canonicalize_zero(candidate_sec);
        return true;
    }
    return false;
}

SaveStatus save_encode_from_elephant(const ElephantState *es,
                                     u8 out_buf[SAVE_BIN_SIZE]) {
    if (es == NULL || out_buf == NULL)
        return SAVE_ERR_NULL_ARG;
    return save_encode_records(es->best_times, out_buf);
}

SaveStatus save_decode_into_elephant(ElephantState *es, const u8 *buf,
                                     size_t len) {
    f32 loaded[GAME_MODE_COUNT];
    SaveStatus status;

    if (es == NULL)
        return SAVE_ERR_NULL_ARG;
    status = save_decode_records(buf, len, loaded, NULL);
    if (status != SAVE_OK)
        return status;

    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        es->best_times[i] = loaded[i];
    return SAVE_OK;
}

const char *save_status_str(SaveStatus status) {
    switch (status) {
    case SAVE_OK:              return "ok";
    case SAVE_ERR_NULL_ARG:    return "null argument";
    case SAVE_ERR_BAD_SIZE:    return "invalid save size";
    case SAVE_ERR_BAD_MAGIC:   return "invalid save magic";
    case SAVE_ERR_BAD_VERSION: return "unsupported save version";
    case SAVE_ERR_BAD_CRC:     return "save checksum mismatch";
    case SAVE_ERR_BAD_VALUE:   return "invalid save value";
    case SAVE_ERR_NOT_BETTER:  return "not better than existing record";
    case SAVE_ERR_NO_SD:       return "SD card unavailable";
    case SAVE_ERR_IO:          return "SD I/O error";
    default:                   return "unknown save status";
    }
}
