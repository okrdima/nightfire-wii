/* game_mode.c — pure mode metadata and balance presets (M6, research D1).
 *
 * No heap, no globals, no wall clock; presets mutate only the returned copy.
 */
#include "game_mode.h"

static const GameModeInfo k_mode_info[GAME_MODE_COUNT] = {
    { "SURVIVAL", "Classic arcade survival. Keep the fire alive." },
    { "CHILL",    "Relaxed gathering. No shadows, slower burn." },
    { "HARDCORE", "Faster burn and relentless shadows." }
};

static int mode_is_valid(GameMode mode) {
    return (u32)mode < (u32)GAME_MODE_COUNT;
}

const GameModeInfo *game_mode_info(GameMode mode) {
    if (!mode_is_valid(mode))
        return &k_mode_info[GAME_MODE_SURVIVAL];
    return &k_mode_info[(u32)mode];
}

BalanceConfig balance_config_for_mode(GameMode mode) {
    BalanceConfig cfg = balance_config_default();

    if (!mode_is_valid(mode))
        return cfg;

    switch ((u32)mode) {
    case GAME_MODE_CHILL:
        cfg.base_drain_per_sec = 0.40f;
        cfg.difficulty_factor = 0.020f;
        cfg.enemy_count = 0u;
        break;
    case GAME_MODE_HARDCORE:
        cfg.base_drain_per_sec = 1.60f;
        cfg.difficulty_factor = 0.090f;
        cfg.enemy_count = 10u;
        cfg.enemy_approach_rate_min = 0.35f;
        cfg.enemy_approach_rate_max = 2.80f;
        break;
    case GAME_MODE_SURVIVAL:
    default:
        break;
    }
    return cfg;
}
