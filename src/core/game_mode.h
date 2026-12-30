/* game_mode.h — selectable game modes and pure balance presets (M6, FR-036..FR-038).
 *
 * Hardware-free core: standard C11 only, no heap, no globals that mutate, no
 * wall clock. Presets are pure functions of the mode enum.
 */
#ifndef NF_CORE_GAME_MODE_H
#define NF_CORE_GAME_MODE_H

#include "balance_config.h"
#include "core_types.h"

typedef enum GameMode {
    GAME_MODE_SURVIVAL = 0,
    GAME_MODE_CHILL    = 1,
    GAME_MODE_HARDCORE = 2,
    GAME_MODE_COUNT    = 3
} GameMode;

typedef struct GameModeInfo {
    const char *name;
    const char *description;
} GameModeInfo;

/* Never NULL. Invalid enum values fall back to Survival metadata. */
const GameModeInfo *game_mode_info(GameMode mode);

/* Pure preset table. Survival returns balance_config_default() unchanged.
 * Chill: base_drain 0.40, difficulty 0.020, enemy_count 0 (inherits default
 *        approach and M9 theft/feedback tunables).
 * Hardcore: base_drain 1.60, difficulty 0.090, enemy_count 10,
 *           approach min 0.35, approach max 2.80 (inherits M9 tunables).
 * Invalid -> Survival. */
BalanceConfig balance_config_for_mode(GameMode mode);

#endif /* NF_CORE_GAME_MODE_H */
