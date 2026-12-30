/* sim.c — fixed-tick driver (contracts/core-api.md, data-model §9).
 *
 * Fixed internal order for determinism (M6 data-model §9 + M9 core-api §5):
 *   flow gate → elephant tick → prop respawn timers → derived campfire light
 *   → input ring push → player movement/aim → controls (dash/swing) → spark
 *   update → gather/stoke action (+ flash timers/audio) → derived light
 *   refresh → [theft timers → enemy update → contact latch → theft →
 *   harass fuel drain, only while !session_over] → audio update → visible
 *   set → telemetry → game-over check.
 * Pure: no heap, no globals, no wall-clock reads; depends only on the two
 * states + the input sample.
 */
#include "sim.h"

#include <math.h>
#include <stddef.h>

#include "audio.h"
#include "campfire_light.h"
#include "controls.h"
#include "enemy.h"
#include "elephant_state.h"
#include "flashlight.h"
#include "game_flow.h"
#include "goldfish_ctx.h"
#include "spark.h"
#include "theft.h"
#include "wood_gathering.h"

void sim_tick(ElephantState *elephant, GoldfishContext *goldfish,
              const SimInput *input) {
    if (elephant == NULL || goldfish == NULL || input == NULL)
        return;

    /* 0. Flow gate (M6): any non-PLAYING screen or consumed input freezes the
     *    whole simulation (Elephant + Goldfish, cooldowns, input history). */
    if (game_flow_handle_input(elephant, goldfish, input))
        return;
    if (goldfish->flow.screen != (u32)GAME_SCREEN_PLAYING)
        return;

    const BalanceConfig *cfg = &elephant->balance;

    /* 1. Persistent (Elephant) update. */
    elephant_state_tick(elephant);

    /* 1a. M3 respawn: inactive props count down toward re-appearing. */
    (void)wood_respawn_tick(elephant);

    /* 1b. Derived campfire light (Goldfish, FR-011): pure function of the
     *     post-tick fuel. Recomputed every tick, never authoritative. */
    goldfish->campfire_light = campfire_light_from_fuel(elephant->campfire_fuel,
                                                        &elephant->balance);

    /* 2. Push the raw sample into the input history ring. */
    goldfish->input_history[goldfish->input_head] = *input;
    goldfish->input_head = (goldfish->input_head + 1u) % INPUT_HISTORY;

    /* 3. Player movement (FR-007): defensive clamp, deadzone, normalized
     *    full-speed step, world clamp. Vertical axis never changes. */
    f32 mx = input->move_x;
    f32 mz = input->move_z;
    if (mx < -1.0f)
        mx = -1.0f;
    else if (mx > 1.0f)
        mx = 1.0f;
    if (mz < -1.0f)
        mz = -1.0f;
    else if (mz > 1.0f)
        mz = 1.0f;

    const f32 mag = hypotf(mx, mz);
    if (mag > cfg->analog_deadzone) {
        /* PRD §2: carrying wood slows movement slightly. Multiplier is
         * derived from BalanceConfig and clamped defensively. */
        f32 slow = 1.0f - cfg->carry_slow_per_prop * (f32)goldfish->carried_count;
        if (slow < 0.1f)
            slow = 0.1f;
        const f32 step = cfg->player_speed_units_per_sec * slow * SIM_DT_SEC;
        const f32 half = cfg->world_half_size;
        f32 px = goldfish->player.pos_x + (mx / mag) * step;
        f32 pz = goldfish->player.pos_z + (mz / mag) * step;
        if (px > half)
            px = half;
        else if (px < -half)
            px = -half;
        if (pz > half)
            pz = half;
        else if (pz < -half)
            pz = -half;
        goldfish->player.pos_x = px;
        goldfish->player.pos_z = pz;
    }

    /* 3b. Aim: project bounded screen coords onto the ground plane and set
     *     yaw from the player→aim vector (data-model §8). aim_x/aim_z stay
     *     stale when the IR dot is not tracked. */
    if (input->aim_valid) {
        f32 sx = (input->aim_screen_x - AIM_SCREEN_CENTER_X) / AIM_SCREEN_HALF_W;
        f32 sy = (input->aim_screen_y - AIM_SCREEN_CENTER_Y) / AIM_SCREEN_HALF_H;
        if (sx < -1.0f)
            sx = -1.0f;
        else if (sx > 1.0f)
            sx = 1.0f;
        if (sy < -1.0f)
            sy = -1.0f;
        else if (sy > 1.0f)
            sy = 1.0f;

        const f32 reach = cfg->world_half_size * AIM_REACH_FRACTION;
        goldfish->player.aim_x = goldfish->player.pos_x + sx * reach;
        goldfish->player.aim_z = goldfish->player.pos_z - sy * reach;
        goldfish->player.aim_valid = true;
        if (sx != 0.0f || sy != 0.0f) {
            const f32 dx = goldfish->player.aim_x - goldfish->player.pos_x;
            const f32 dz = goldfish->player.aim_z - goldfish->player.pos_z;
            goldfish->player.yaw = atan2f(dx, dz);
        }
    } else {
        goldfish->player.aim_valid = false;
    }

    /* 3c. M6 controls: dash/repel on B/Z and swing rising edge. */
    const ControlsTickResult controls =
        controls_tick(elephant, goldfish, input);

    /* 3d. M3 spark particle update (Goldfish only). Existing particles age
     *     before any new burst is emitted below. */
    spark_update(goldfish, cfg);

    /* 3e. M3 gather/stoke action on A press OR swing trigger (FR-017/018/019):
     *     context-sensitive — stoke near the fire with wood, else pickup.
     *     Both sources on the same tick still cause exactly one call. */
    if ((input->buttons_down & SIM_BUTTON_INTERACT) != 0u ||
        controls.swing_triggered != 0u) {
        wood_handle_interact(elephant, goldfish, goldfish->player.pos_x,
                             goldfish->player.pos_z);
    }

    /* 3f. Recompute the derived light so a stoke relights in the same tick
     *     (FR-011; light is a pure function of current fuel). */
    goldfish->campfire_light = campfire_light_from_fuel(elephant->campfire_fuel,
                                                        &elephant->balance);

    /* 3g. M4/M9 enemy step (FR-022/023/024/088): derive the pure flashlight
     *     cone from the IR-projected player aim; timers decrement once per
     *     playing tick; enemies update only until the session-end contact
     *     latch fires (then they stay bit-frozen). theft_step runs after the
     *     contact latch, so a contact/game-over tick never steals. */
    const FlashlightCone cone =
        flashlight_cone_from_player(&goldfish->player, cfg);
    if (!goldfish->session_over) {
        theft_timers_tick(goldfish);
        const EnemyTickResult er =
            enemy_update(elephant->enemies, elephant->enemy_count,
                         elephant->campfire_fuel, goldfish->campfire_light.radius,
                         &cone, cfg, goldfish->player.pos_x, goldfish->player.pos_z);
        if (er.contact != 0u)
            goldfish->session_over = 1u;
        theft_step(elephant, goldfish, &er);

        /* PRD §2: enemies harassing the player drain fuel faster. */
        const f32 harass = enemy_harass_drain(er.harass_count, cfg);
        if (harass > 0.0f && !goldfish->session_over) {
            f32 fuel = elephant->campfire_fuel - harass;
            if (fuel < cfg->fuel_min)
                fuel = cfg->fuel_min;
            else if (fuel > cfg->fuel_max)
                fuel = cfg->fuel_max;
            elephant->campfire_fuel = fuel;
            goldfish->campfire_light =
                campfire_light_from_fuel(fuel, cfg);
        }
    }

    /* 3h. M4 audio derived mix + core event emission (FR-025). */
    audio_update(elephant, goldfish);

    /* 4. Visible set: player entity id 0 + alive enemy ids 1..enemy_count,
     *    capped at MAX_VISIBLE (seed-independent: ids only, no coordinates). */
    goldfish->visible_entity_ids[0] = 0u;
    goldfish->visible_count = 1u;
    for (u32 i = 0u; i < elephant->enemy_count && i < (u32)MAX_ENEMIES; i++) {
        if (!elephant->enemies[i].alive)
            continue;
        if (goldfish->visible_count >= (u16)MAX_VISIBLE)
            break;
        goldfish->visible_entity_ids[goldfish->visible_count] =
            (u16)(i + 1u);
        goldfish->visible_count++;
    }
    for (u32 i = (u32)goldfish->visible_count; i < (u32)MAX_VISIBLE; i++)
        goldfish->visible_entity_ids[i] = 0u;

    /* 5. Telemetry. */
    goldfish->telemetry.tick_index++;

    /* 6. M6 game-over transition when fuel is exhausted. */
    if (elephant->campfire_fuel <= cfg->fuel_min)
        game_flow_enter_game_over(elephant, goldfish);
}
