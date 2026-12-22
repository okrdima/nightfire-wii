/* platform_save.c — thin Wii libfat adapter for save.bin (M5 v1, M6 v2).
 *
 * Strictly delegates serialization and validation to src/core/save_codec.c.
 * Zero heap allocation, no log spam, graceful RAM-only fallback on SD failure.
 */
#include "platform_save.h"

#include <errno.h>
#include <fat.h>
#include <stdio.h>
#include <sys/stat.h>

static bool g_sd_ready = false;

static bool ensure_dir(const char *path) {
    if (mkdir(path, 0755) == 0)
        return true;
    return errno == EEXIST;
}

bool platform_save_init(void) {
    if (!g_sd_ready)
        g_sd_ready = fatInitDefault();
    return g_sd_ready;
}

bool platform_save_is_ready(void) {
    return g_sd_ready;
}

SaveStatus platform_save_load(ElephantState *es) {
    u8 buf[SAVE_BIN_SIZE + 1u];
    FILE *fp;
    size_t nread;

    if (es == NULL)
        return SAVE_ERR_NULL_ARG;
    if (!g_sd_ready)
        return SAVE_ERR_NO_SD;

    fp = fopen(PLATFORM_SAVE_PATH, "rb");
    if (fp == NULL)
        return SAVE_ERR_IO;

    /* Read up to SAVE_BIN_SIZE + 1 bytes to reject oversized files without
     * seeking or dynamic buffers. */
    nread = fread(buf, 1u, sizeof buf, fp);
    if (ferror(fp) != 0) {
        (void)fclose(fp);
        return SAVE_ERR_IO;
    }
    if (fclose(fp) != 0)
        return SAVE_ERR_IO;

    return save_decode_into_elephant(es, buf, nread);
}

SaveStatus platform_save_write(const ElephantState *es) {
    u8 buf[SAVE_BIN_SIZE];
    SaveStatus status;
    FILE *fp;
    size_t written;

    if (es == NULL)
        return SAVE_ERR_NULL_ARG;

    status = save_encode_from_elephant(es, buf);
    if (status != SAVE_OK)
        return status;

    /* RAM record is already updated; degrade silently if SD is absent. */
    if (!g_sd_ready)
        return SAVE_ERR_NO_SD;

    if (!ensure_dir(PLATFORM_SAVE_DIR_ROOT) ||
        !ensure_dir(PLATFORM_SAVE_DIR_APP)) {
        return SAVE_ERR_IO;
    }

    fp = fopen(PLATFORM_SAVE_PATH, "wb");
    if (fp == NULL)
        return SAVE_ERR_IO;

    written = fwrite(buf, 1u, SAVE_BIN_SIZE, fp);
    if (written != SAVE_BIN_SIZE) {
        (void)fclose(fp);
        return SAVE_ERR_IO;
    }
    if (fflush(fp) != 0) {
        (void)fclose(fp);
        return SAVE_ERR_IO;
    }
    if (fclose(fp) != 0)
        return SAVE_ERR_IO;

    return SAVE_OK;
}

SaveStatus platform_save_save_if_best(ElephantState *es, f32 candidate_sec) {
    if (es == NULL)
        return SAVE_ERR_NULL_ARG;
    if (!save_commit_best(es, es->mode, candidate_sec))
        return SAVE_ERR_NOT_BETTER;
    return platform_save_write(es);
}
