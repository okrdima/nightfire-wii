/* M5/M6 host tests — save.bin codec (v2 current, v1 legacy migration),
 * corruption variants, ElephantState isolation, and BalanceConfig
 * analog_deadzone (0.15f) boundary behavior (FR-029..FR-035, FR-041).
 *
 * Registered directly from tests/test_main.c (post-merge integration).
 */
#include <math.h>
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h"
#include "game_mode.h"
#include "goldfish_ctx.h"
#include "save_codec.h"
#include "sim.h"

/* Helper: pack u32 LE for crafting adversarial/corrupt wire buffers. */
static void put_u32_le(u8 *dst, u32 v) {
    dst[0] = (u8)(v & 0xFFu);
    dst[1] = (u8)((v >> 8) & 0xFFu);
    dst[2] = (u8)((v >> 16) & 0xFFu);
    dst[3] = (u8)((v >> 24) & 0xFFu);
}

static void put_f32_le(u8 *dst, f32 v) {
    u32 bits = 0u;
    memcpy(&bits, &v, sizeof bits);
    put_u32_le(dst, bits);
}

static void build_v1_raw(u8 out[SAVE_BIN_SIZE_V1], const char magic[4],
                         u32 version, f32 best_time_sec) {
    memcpy(out, magic, SAVE_MAGIC_LEN);
    put_u32_le(out + SAVE_VERSION_OFFSET, version);
    put_f32_le(out + SAVE_BEST_OFFSET, best_time_sec);
    put_u32_le(out + SAVE_CRC_OFFSET_V1, save_crc32(out, SAVE_CRC_OFFSET_V1));
}

static void build_v2_raw(u8 out[SAVE_BIN_SIZE], const char magic[4],
                         u32 version, const f32 times[GAME_MODE_COUNT]) {
    memcpy(out, magic, SAVE_MAGIC_LEN);
    put_u32_le(out + SAVE_VERSION_OFFSET, version);
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        put_f32_le(out + SAVE_RECORDS_OFFSET + 4u * i, times[i]);
    put_u32_le(out + SAVE_CRC_OFFSET, save_crc32(out, SAVE_CRC_OFFSET));
}

/* ---- CRC-32 & Wire Format (FR-029, FR-041) ------------------------------ */

TEST(test_save_crc32_standard_vector) {
    static const u8 vec[] = "123456789";
    ASSERT_EQ_U32(0xCBF43926u, save_crc32(vec, 9u));
    ASSERT_EQ_U32(0u, save_crc32(NULL, 9u));
    ASSERT_EQ_U32(0u, save_crc32(vec, 0u));
}

TEST(test_save_v1_wire_layout_16_bytes_le) {
    u8 buf[SAVE_BIN_SIZE_V1];
    u8 expected_f32[4];
    u32 expected_crc;

    ASSERT_EQ_INT(16, (int)SAVE_BIN_SIZE_V1);
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(12.5f, buf));

    /* Magic "NFW1" */
    ASSERT_EQ_INT('N', (int)buf[0]);
    ASSERT_EQ_INT('F', (int)buf[1]);
    ASSERT_EQ_INT('W', (int)buf[2]);
    ASSERT_EQ_INT('1', (int)buf[3]);

    /* Version 1u LE */
    ASSERT_EQ_INT(0x01, (int)buf[4]);
    ASSERT_EQ_INT(0x00, (int)buf[5]);
    ASSERT_EQ_INT(0x00, (int)buf[6]);
    ASSERT_EQ_INT(0x00, (int)buf[7]);

    /* IEEE-754 float 12.5f LE */
    put_f32_le(expected_f32, 12.5f);
    ASSERT_MEM_EQ(expected_f32, buf + SAVE_BEST_OFFSET, 4u);

    /* Trailing CRC-32 LE over [0..11] */
    expected_crc = save_crc32(buf, SAVE_CRC_OFFSET_V1);
    ASSERT_EQ_U32(expected_crc,
                  ((u32)buf[12]) | ((u32)buf[13] << 8) |
                  ((u32)buf[14] << 16) | ((u32)buf[15] << 24));
}

TEST(test_save_v2_wire_layout_24_bytes_le) {
    static const f32 times[GAME_MODE_COUNT] = { 12.5f, 61.0f, 2.25f };
    u8 buf[SAVE_BIN_SIZE];
    u8 expected_f32[4];
    u32 expected_crc;

    ASSERT_EQ_INT(24, (int)SAVE_BIN_SIZE);
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(times, buf));

    /* Magic "NFW2" */
    ASSERT_EQ_INT('N', (int)buf[0]);
    ASSERT_EQ_INT('F', (int)buf[1]);
    ASSERT_EQ_INT('W', (int)buf[2]);
    ASSERT_EQ_INT('2', (int)buf[3]);

    /* Version 2u LE */
    ASSERT_EQ_INT(0x02, (int)buf[4]);
    ASSERT_EQ_INT(0x00, (int)buf[5]);
    ASSERT_EQ_INT(0x00, (int)buf[6]);
    ASSERT_EQ_INT(0x00, (int)buf[7]);

    /* Three record floats at offsets 8, 12, 16 (LE). */
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++) {
        put_f32_le(expected_f32, times[i]);
        ASSERT_MEM_EQ(expected_f32, buf + SAVE_RECORDS_OFFSET + 4u * i, 4u);
    }

    /* Trailing CRC-32 LE over [0..19] */
    expected_crc = save_crc32(buf, SAVE_CRC_OFFSET);
    ASSERT_EQ_U32(expected_crc,
                  ((u32)buf[20]) | ((u32)buf[21] << 8) |
                  ((u32)buf[22] << 16) | ((u32)buf[23] << 24));
}

TEST(test_save_v2_roundtrip_values) {
    static const f32 samples[][GAME_MODE_COUNT] = {
        { 0.0f, 0.0f, 0.0f },
        { 0.25f, 42.75f, 3599.5f },
        { 86400.0f, 1.0f, 99.0f }
    };
    for (size_t i = 0u; i < sizeof samples / sizeof samples[0]; i++) {
        u8 buf[SAVE_BIN_SIZE];
        f32 out[GAME_MODE_COUNT] = { -999.0f, -999.0f, -999.0f };
        SaveFormat fmt = (SaveFormat)0;
        ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(samples[i], buf));
        ASSERT_EQ_INT(SAVE_OK,
                      (int)save_decode_records(buf, sizeof buf, out, &fmt));
        ASSERT_EQ_INT(SAVE_FORMAT_V2, (int)fmt);
        for (u32 m = 0u; m < (u32)GAME_MODE_COUNT; m++)
            ASSERT_EQ_F(samples[i][m], out[m]);
    }
}

TEST(test_save_v1_roundtrip_and_migration) {
    static const f32 samples[] = { 0.0f, 0.25f, 42.75f, 3599.5f, 86400.0f };
    for (size_t i = 0u; i < sizeof samples / sizeof samples[0]; i++) {
        u8 buf[SAVE_BIN_SIZE_V1];
        f32 out = -999.0f;
        f32 rec[GAME_MODE_COUNT] = { -1.0f, -1.0f, -1.0f };
        SaveFormat fmt = (SaveFormat)0;
        ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(samples[i], buf));
        ASSERT_EQ_INT(SAVE_OK,
                      (int)save_decode_best_time(buf, sizeof buf, &out));
        ASSERT_EQ_F(samples[i], out);

        ASSERT_EQ_INT(SAVE_OK,
                      (int)save_decode_records(buf, sizeof buf, rec, &fmt));
        ASSERT_EQ_INT(SAVE_FORMAT_V1, (int)fmt);
        ASSERT_EQ_F(samples[i], rec[GAME_MODE_SURVIVAL]);
        ASSERT_EQ_F(0.0f, rec[GAME_MODE_CHILL]);
        ASSERT_EQ_F(0.0f, rec[GAME_MODE_HARDCORE]);
    }

    /* Decode into ElephantState: v1 maps to Survival, other modes zeroed even
     * if stale values were present. */
    ElephantState es;
    elephant_state_init(&es, 1u);
    es.best_times[GAME_MODE_CHILL] = 55.0f;
    es.best_times[GAME_MODE_HARDCORE] = 66.0f;
    u8 buf[SAVE_BIN_SIZE_V1];
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(128.75f, buf));
    ASSERT_EQ_INT(SAVE_OK,
                  (int)save_decode_into_elephant(&es, buf, sizeof buf));
    ASSERT_EQ_F(128.75f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_HARDCORE]);
}

TEST(test_save_canonicalizes_negative_zero) {
    u8 buf_pos[SAVE_BIN_SIZE_V1];
    u8 buf_neg[SAVE_BIN_SIZE_V1];
    u8 raw_neg[SAVE_BIN_SIZE_V1];
    f32 out = -1.0f;

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(0.0f, buf_pos));
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(-0.0f, buf_neg));
    ASSERT_MEM_EQ(buf_pos, buf_neg, SAVE_BIN_SIZE_V1);

    build_v1_raw(raw_neg, "NFW1", SAVE_FORMAT_VERSION_V1, -0.0f);
    ASSERT_EQ_INT(SAVE_OK,
                  (int)save_decode_best_time(raw_neg, sizeof raw_neg, &out));
    ASSERT_EQ_F(0.0f, out);
    ASSERT_FALSE(signbit(out) != 0);

    /* v2 canonicalizes every record too. */
    f32 neg[GAME_MODE_COUNT] = { -0.0f, -0.0f, -0.0f };
    f32 out3[GAME_MODE_COUNT] = { -1.0f, -1.0f, -1.0f };
    u8 buf2[SAVE_BIN_SIZE];
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(neg, buf2));
    ASSERT_EQ_INT(SAVE_OK,
                  (int)save_decode_records(buf2, sizeof buf2, out3, NULL));
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        ASSERT_FALSE(signbit(out3[i]) != 0);
}

/* ---- Error & Corruption Variants (FR-031, FR-035, SC-018) --------------- */

TEST(test_save_rejects_null_args) {
    u8 buf1[SAVE_BIN_SIZE_V1];
    u8 buf2[SAVE_BIN_SIZE];
    f32 out = 7.0f;
    f32 rec[GAME_MODE_COUNT];
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG, (int)save_encode_best_time(5.0f, NULL));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_decode_best_time(NULL, SAVE_BIN_SIZE_V1, &out));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_decode_best_time(buf1, SAVE_BIN_SIZE_V1, NULL));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG, (int)save_encode_records(NULL, buf2));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_encode_records((const f32[GAME_MODE_COUNT]){0.0f,
                                                                        0.0f,
                                                                        0.0f},
                                           NULL));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_decode_records(NULL, SAVE_BIN_SIZE, rec, NULL));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_decode_records(buf2, SAVE_BIN_SIZE, NULL, NULL));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG, (int)save_encode_from_elephant(NULL, buf2));
    ASSERT_EQ_INT(SAVE_ERR_NULL_ARG,
                  (int)save_decode_into_elephant(NULL, buf2, SAVE_BIN_SIZE));
    ASSERT_EQ_F(7.0f, out);
}

TEST(test_save_rejects_truncated_and_oversized) {
    u8 buf[SAVE_BIN_SIZE * 2];
    static const size_t bad_lens[] = { 0u, 1u, 4u, 12u, 15u, 17u, 32u };
    f32 rec[GAME_MODE_COUNT] = { 1.0f, 2.0f, 3.0f };
    memset(buf, 0, sizeof buf);
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(33.0f, buf));

    for (size_t i = 0u; i < sizeof bad_lens / sizeof bad_lens[0]; i++) {
        f32 out = 99.0f;
        ASSERT_EQ_INT(SAVE_ERR_BAD_SIZE,
                      (int)save_decode_best_time(buf, bad_lens[i], &out));
        ASSERT_EQ_F(99.0f, out);
    }

    /* v2 record: every length != 24 rejected; < 8 header bytes is BAD_SIZE. */
    static const f32 t3[GAME_MODE_COUNT] = { 1.0f, 2.0f, 3.0f };
    u8 v2[SAVE_BIN_SIZE];
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(t3, v2));
    static const size_t bad_v2_lens[] = { 0u, 4u, 7u, 8u, 12u, 16u, 23u, 25u,
                                          32u };
    for (size_t i = 0u; i < sizeof bad_v2_lens / sizeof bad_v2_lens[0]; i++) {
        SaveFormat fmt = (SaveFormat)77;
        ASSERT_EQ_INT(SAVE_ERR_BAD_SIZE,
                      (int)save_decode_records(v2, bad_v2_lens[i], rec, &fmt));
        ASSERT_EQ_INT(77, (int)fmt); /* untouched */
        ASSERT_EQ_F(1.0f, rec[0]);
        ASSERT_EQ_F(2.0f, rec[1]);
        ASSERT_EQ_F(3.0f, rec[2]);
    }
}

TEST(test_save_rejects_bad_magic) {
    u8 buf[SAVE_BIN_SIZE_V1];
    f32 out = 55.0f;
    build_v1_raw(buf, "NFW0", SAVE_FORMAT_VERSION_V1, 10.0f);
    ASSERT_EQ_INT(SAVE_ERR_BAD_MAGIC,
                  (int)save_decode_best_time(buf, sizeof buf, &out));
    ASSERT_EQ_F(55.0f, out);

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(10.0f, buf));
    buf[0] ^= 0x01u;
    ASSERT_EQ_INT(SAVE_ERR_BAD_MAGIC,
                  (int)save_decode_best_time(buf, sizeof buf, &out));
    ASSERT_EQ_F(55.0f, out);

    /* decode_records: unknown magic -> BAD_MAGIC once >= 8 header bytes. */
    u8 v2[SAVE_BIN_SIZE];
    static const f32 t3[GAME_MODE_COUNT] = { 1.0f, 2.0f, 3.0f };
    build_v2_raw(v2, "NFW9", SAVE_FORMAT_VERSION, t3);
    f32 rec[GAME_MODE_COUNT] = { 4.0f, 5.0f, 6.0f };
    SaveFormat fmt = (SaveFormat)77;
    ASSERT_EQ_INT(SAVE_ERR_BAD_MAGIC,
                  (int)save_decode_records(v2, sizeof v2, rec, &fmt));
    ASSERT_EQ_INT(77, (int)fmt);
    ASSERT_EQ_F(4.0f, rec[0]);
}

TEST(test_save_rejects_bad_and_future_version) {
    static const u32 bad_versions[] = { 0u, 2u, 99u, UINT32_MAX };
    for (size_t i = 0u; i < sizeof bad_versions / sizeof bad_versions[0]; i++) {
        u8 buf[SAVE_BIN_SIZE_V1];
        f32 out = 123.0f;
        build_v1_raw(buf, "NFW1", bad_versions[i], 20.0f);
        ASSERT_EQ_INT(SAVE_ERR_BAD_VERSION,
                      (int)save_decode_best_time(buf, sizeof buf, &out));
        ASSERT_EQ_F(123.0f, out);
    }

    /* decode_records: version must match magic (1 for NFW1, 2 for NFW2). */
    u8 v1[SAVE_BIN_SIZE_V1];
    build_v1_raw(v1, "NFW1", 2u, 20.0f);
    f32 rec[GAME_MODE_COUNT];
    SaveFormat fmt = (SaveFormat)77;
    ASSERT_EQ_INT(SAVE_ERR_BAD_VERSION,
                  (int)save_decode_records(v1, sizeof v1, rec, &fmt));
    ASSERT_EQ_INT(77, (int)fmt);

    static const f32 t3[GAME_MODE_COUNT] = { 1.0f, 2.0f, 3.0f };
    u8 v2[SAVE_BIN_SIZE];
    build_v2_raw(v2, "NFW2", SAVE_FORMAT_VERSION_V1, t3);
    ASSERT_EQ_INT(SAVE_ERR_BAD_VERSION,
                  (int)save_decode_records(v2, sizeof v2, rec, &fmt));
    ASSERT_EQ_INT(77, (int)fmt);
}

TEST(test_save_rejects_crc_mismatch) {
    u8 buf[SAVE_BIN_SIZE_V1];
    f32 out = 77.0f;

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(64.0f, buf));
    buf[SAVE_BEST_OFFSET] ^= 0x01u; /* flip payload byte */
    ASSERT_EQ_INT(SAVE_ERR_BAD_CRC,
                  (int)save_decode_best_time(buf, sizeof buf, &out));
    ASSERT_EQ_F(77.0f, out);

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(64.0f, buf));
    buf[SAVE_CRC_OFFSET_V1 + 3u] ^= 0x80u; /* flip checksum byte */
    ASSERT_EQ_INT(SAVE_ERR_BAD_CRC,
                  (int)save_decode_best_time(buf, sizeof buf, &out));
    ASSERT_EQ_F(77.0f, out);

    /* v2: payload or checksum flip -> BAD_CRC, outputs/format untouched. */
    static const f32 t3[GAME_MODE_COUNT] = { 10.0f, 20.0f, 30.0f };
    u8 v2[SAVE_BIN_SIZE];
    f32 rec[GAME_MODE_COUNT] = { 4.0f, 5.0f, 6.0f };
    SaveFormat fmt = (SaveFormat)77;
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(t3, v2));
    v2[SAVE_RECORDS_OFFSET + 4u] ^= 0x01u;
    ASSERT_EQ_INT(SAVE_ERR_BAD_CRC,
                  (int)save_decode_records(v2, sizeof v2, rec, &fmt));
    ASSERT_EQ_INT(77, (int)fmt);
    ASSERT_EQ_F(4.0f, rec[0]);

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_records(t3, v2));
    v2[SAVE_CRC_OFFSET + 1u] ^= 0x80u;
    ASSERT_EQ_INT(SAVE_ERR_BAD_CRC,
                  (int)save_decode_records(v2, sizeof v2, rec, &fmt));
    ASSERT_EQ_INT(77, (int)fmt);
}

TEST(test_save_rejects_invalid_floats) {
    static const f32 bad_vals[] = { -0.001f, -10.0f, INFINITY, -INFINITY, NAN };
    for (size_t i = 0u; i < sizeof bad_vals / sizeof bad_vals[0]; i++) {
        u8 buf[SAVE_BIN_SIZE_V1];
        u8 sentinel[SAVE_BIN_SIZE_V1];
        f32 out = 88.0f;

        memset(buf, 0xA5, sizeof buf);
        memset(sentinel, 0xA5, sizeof sentinel);
        ASSERT_EQ_INT(SAVE_ERR_BAD_VALUE,
                      (int)save_encode_best_time(bad_vals[i], buf));
        ASSERT_MEM_EQ(sentinel, buf, sizeof buf);

        build_v1_raw(buf, "NFW1", SAVE_FORMAT_VERSION_V1, bad_vals[i]);
        ASSERT_EQ_INT(SAVE_ERR_BAD_VALUE,
                      (int)save_decode_best_time(buf, sizeof buf, &out));
        ASSERT_EQ_F(88.0f, out);

        /* v2 encode rejects if any record is invalid and leaves buffer. */
        f32 t3[GAME_MODE_COUNT] = { 1.0f, 2.0f, 3.0f };
        t3[i % 3u] = bad_vals[i];
        u8 v2[SAVE_BIN_SIZE];
        u8 v2sent[SAVE_BIN_SIZE];
        memset(v2, 0x5A, sizeof v2);
        memset(v2sent, 0x5A, sizeof v2sent);
        ASSERT_EQ_INT(SAVE_ERR_BAD_VALUE, (int)save_encode_records(t3, v2));
        ASSERT_MEM_EQ(v2sent, v2, sizeof v2);

        /* v2 decode rejects an invalid record after valid CRC. */
        f32 raw3[GAME_MODE_COUNT] = { 1.0f, bad_vals[i], 3.0f };
        build_v2_raw(v2, "NFW2", SAVE_FORMAT_VERSION, raw3);
        f32 rec[GAME_MODE_COUNT] = { 4.0f, 5.0f, 6.0f };
        SaveFormat fmt = (SaveFormat)77;
        ASSERT_EQ_INT(SAVE_ERR_BAD_VALUE,
                      (int)save_decode_records(v2, sizeof v2, rec, &fmt));
        ASSERT_EQ_INT(77, (int)fmt);
        ASSERT_EQ_F(4.0f, rec[0]);
        ASSERT_EQ_F(5.0f, rec[1]);
        ASSERT_EQ_F(6.0f, rec[2]);
    }
}

/* ---- Non-Overwrite & ElephantState Isolation (FR-030, FR-031, FR-041) ---- */

TEST(test_save_commit_best_strict_rules) {
    ElephantState es;
    elephant_state_init(&es, 42u);

    ASSERT_FALSE(save_commit_best(NULL, GAME_MODE_SURVIVAL, 10.0f));
    ASSERT_FALSE(save_commit_best(&es, (GameMode)GAME_MODE_COUNT, 10.0f));
    ASSERT_FALSE(save_commit_best(&es, (GameMode)-1, 10.0f));
    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, 0.0f));
    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, -5.0f));
    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, NAN));
    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, INFINITY));
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_SURVIVAL]);

    ASSERT_TRUE(save_commit_best(&es, GAME_MODE_SURVIVAL, 45.25f));
    ASSERT_EQ_F(45.25f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_CHILL]);

    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, 45.25f));
    ASSERT_FALSE(save_commit_best(&es, GAME_MODE_SURVIVAL, 12.0f));
    ASSERT_EQ_F(45.25f, es.best_times[GAME_MODE_SURVIVAL]);

    ASSERT_TRUE(save_commit_best(&es, GAME_MODE_SURVIVAL, 45.5f));
    ASSERT_EQ_F(45.5f, es.best_times[GAME_MODE_SURVIVAL]);

    /* Per-mode independence. */
    ASSERT_TRUE(save_commit_best(&es, GAME_MODE_CHILL, 100.0f));
    ASSERT_EQ_F(100.0f, es.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(45.5f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_HARDCORE]);
    ASSERT_TRUE(save_commit_best(&es, GAME_MODE_HARDCORE, 9.0f));
    ASSERT_EQ_F(9.0f, es.best_times[GAME_MODE_HARDCORE]);
}

TEST(test_save_elephant_isolation) {
    ElephantState src, dst, snapshot;
    u8 buf[SAVE_BIN_SIZE];

    elephant_state_init(&src, 0xCAFEBABEu);
    src.session_time_sec = 99.0f;
    src.campfire_fuel = 37.0f;
    src.static_props[0].x = 5.0f;
    src.static_props[0].active = 1u;
    ASSERT_TRUE(save_commit_best(&src, GAME_MODE_SURVIVAL, 128.75f));
    ASSERT_TRUE(save_commit_best(&src, GAME_MODE_CHILL, 250.5f));
    ASSERT_TRUE(save_commit_best(&src, GAME_MODE_HARDCORE, 12.0f));

    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_from_elephant(&src, buf));

    elephant_state_init(&dst, 0x11223344u);
    dst.session_time_sec = 3.0f;
    dst.campfire_fuel = 80.0f;
    snapshot = dst;

    ASSERT_EQ_INT(SAVE_OK, (int)save_decode_into_elephant(&dst, buf, sizeof buf));
    ASSERT_EQ_F(128.75f, dst.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(250.5f, dst.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(12.0f, dst.best_times[GAME_MODE_HARDCORE]);

    /* Every non-best_times field must remain identical. */
    memcpy(dst.best_times, snapshot.best_times, sizeof dst.best_times);
    ASSERT_MEM_EQ(&snapshot, &dst, sizeof dst);

    /* Corrupt decode leaves the entire ElephantState byte-identical. */
    snapshot = dst;
    memcpy(dst.best_times, src.best_times, sizeof dst.best_times);
    snapshot = dst;
    buf[SAVE_CRC_OFFSET] ^= 0xFFu;
    ASSERT_EQ_INT(SAVE_ERR_BAD_CRC,
                  (int)save_decode_into_elephant(&dst, buf, sizeof buf));
    ASSERT_MEM_EQ(&snapshot, &dst, sizeof dst);
}

TEST(test_save_status_str_non_null) {
    static const SaveStatus all[] = {
        SAVE_OK, SAVE_ERR_NULL_ARG, SAVE_ERR_BAD_SIZE, SAVE_ERR_BAD_MAGIC,
        SAVE_ERR_BAD_VERSION, SAVE_ERR_BAD_CRC, SAVE_ERR_BAD_VALUE,
        SAVE_ERR_NOT_BETTER, SAVE_ERR_NO_SD, SAVE_ERR_IO, (SaveStatus)999
    };
    for (size_t i = 0u; i < sizeof all / sizeof all[0]; i++) {
        const char *s = save_status_str(all[i]);
        ASSERT_TRUE(s != NULL && s[0] != '\0');
    }
}

/* ---- Nunchuk Deadzone Boundary Tests (FR-034, FR-035) ------------------- */

TEST(test_deadzone_config_is_point_15) {
    BalanceConfig cfg = balance_config_default();
    ASSERT_EQ_F(0.15f, cfg.analog_deadzone);
}

TEST(test_deadzone_rest_and_sub_threshold) {
    static const f32 inputs[][2] = {
        {  0.00f,  0.00f }, /* rest */
        {  0.14f,  0.00f }, /* below positive X */
        {  0.15f,  0.00f }, /* exact threshold */
        { -0.15f,  0.00f }, /* exact negative threshold */
        {  0.00f, -0.14f }, /* below negative Z */
        {  0.10f,  0.10f }, /* diagonal mag ≈ 0.1414 <= 0.15 */
    };
    for (size_t i = 0u; i < sizeof inputs / sizeof inputs[0]; i++) {
        ElephantState es;
        GoldfishContext gc;
        SimInput in;
        elephant_state_init(&es, 9u);
        goldfish_ctx_init(&gc);
        memset(&in, 0, sizeof in);
        in.move_x = inputs[i][0];
        in.move_z = inputs[i][1];
        sim_tick(&es, &gc, &in);
        ASSERT_EQ_F(0.0f, gc.player.pos_x);
        ASSERT_EQ_F(0.0f, gc.player.pos_z);
    }
}

TEST(test_deadzone_above_threshold_moves) {
    const f32 step = 8.0f * SIM_DT_SEC;
    ElephantState es;
    GoldfishContext gc;
    SimInput in;

    /* Just above threshold on +X */
    elephant_state_init(&es, 9u);
    goldfish_ctx_init(&gc);
    memset(&in, 0, sizeof in);
    in.move_x = 0.16f;
    sim_tick(&es, &gc, &in);
    ASSERT_NEAR(step, gc.player.pos_x, 1e-5f);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);

    /* Negative direction above threshold */
    elephant_state_init(&es, 9u);
    goldfish_ctx_init(&gc);
    memset(&in, 0, sizeof in);
    in.move_z = -0.25f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    ASSERT_NEAR(-step, gc.player.pos_z, 1e-5f);

    /* Diagonal just above threshold (mag ≈ 0.1697 > 0.15) */
    elephant_state_init(&es, 9u);
    goldfish_ctx_init(&gc);
    memset(&in, 0, sizeof in);
    in.move_x = 0.12f;
    in.move_z = 0.12f;
    sim_tick(&es, &gc, &in);
    ASSERT_NEAR(step * 0.70710678f, gc.player.pos_x, 1e-4f);
    ASSERT_NEAR(step * 0.70710678f, gc.player.pos_z, 1e-4f);
}

void nf_suite_save_codec_run(void) {
    printf("\n[suite] save codec & deadzone (M5/M6)\n");
    RUN_TEST(test_save_crc32_standard_vector);
    RUN_TEST(test_save_v1_wire_layout_16_bytes_le);
    RUN_TEST(test_save_v2_wire_layout_24_bytes_le);
    RUN_TEST(test_save_v2_roundtrip_values);
    RUN_TEST(test_save_v1_roundtrip_and_migration);
    RUN_TEST(test_save_canonicalizes_negative_zero);
    RUN_TEST(test_save_rejects_null_args);
    RUN_TEST(test_save_rejects_truncated_and_oversized);
    RUN_TEST(test_save_rejects_bad_magic);
    RUN_TEST(test_save_rejects_bad_and_future_version);
    RUN_TEST(test_save_rejects_crc_mismatch);
    RUN_TEST(test_save_rejects_invalid_floats);
    RUN_TEST(test_save_commit_best_strict_rules);
    RUN_TEST(test_save_elephant_isolation);
    RUN_TEST(test_save_status_str_non_null);
    RUN_TEST(test_deadzone_config_is_point_15);
    RUN_TEST(test_deadzone_rest_and_sub_threshold);
    RUN_TEST(test_deadzone_above_threshold_moves);
}
