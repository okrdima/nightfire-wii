/* platform_save.h — thin Wii SD/FAT adapter for save.bin (FR-030, FR-031, M5).
 *
 * All filesystem/libfat I/O lives in src/platform/platform_save.c. Encoding,
 * decoding, versioning, and CRC-32 validation delegate to src/core/save_codec.h.
 * Zero heap allocation; degrades silently to RAM-only records if SD is absent,
 * full, or write-protected.
 */
#ifndef NF_PLATFORM_SAVE_H
#define NF_PLATFORM_SAVE_H

#include <stdbool.h>

#include "save_codec.h"

/* Underscore matches .spec/prd.md §6, AGENTS.md §6, .agents/rules/wii-hardware.md,
 * and Makefile TARGET := nightfire_wii (see specs/005-persistence-hw/research.md D3). */
#define PLATFORM_SAVE_DIR_ROOT "sd:/apps"
#define PLATFORM_SAVE_DIR_APP  "sd:/apps/nightfire_wii"
#define PLATFORM_SAVE_PATH     "sd:/apps/nightfire_wii/save.bin"

/* Attempt to mount the SD card once via libfat. Returns true if ready. */
bool platform_save_init(void);

/* Returns whether platform_save_init() succeeded. */
bool platform_save_is_ready(void);

/* Read PLATFORM_SAVE_PATH and validate into es->best_time_sec via save_codec.
 * On missing SD, missing file, or any corruption, leaves es unchanged. */
SaveStatus platform_save_load(ElephantState *es);

/* Update es->best_time_sec strictly when candidate_sec is better, then write
 * the 16-byte record to PLATFORM_SAVE_PATH (creating parent directories as
 * needed). On SD failure, the new RAM record in es remains intact. */
SaveStatus platform_save_save_if_best(ElephantState *es, f32 candidate_sec);

#endif /* NF_PLATFORM_SAVE_H */
