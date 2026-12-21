/* sim.h — the platform→core boundary contract + fixed-tick driver.
 *
 * SimInput is the ONLY type crossing the boundary downward (Constitution IV,
 * contracts/core-api.md). sim_tick advances the simulation by exactly one
 * fixed tick; the internal step order is fixed for determinism (data-model §9).
 */
#ifndef NF_CORE_SIM_H
#define NF_CORE_SIM_H

#include <stdbool.h>

#include "core_types.h"

/* Forward declarations — full definitions live in elephant_state.h /
 * goldfish_ctx.h. sim_tick needs the types by pointer only, so the boundary
 * header stays free of struct definitions (no include cycle). */
typedef struct ElephantState ElephantState;
typedef struct GoldfishContext GoldfishContext;

/* Plain-data boundary type (Constitution IV): platform fills it, core reads it. */
typedef struct SimInput {
    f32  move_x, move_z;        /* normalized [-1,1], pre-deadzone; core clamps defensively */
    bool aim_valid;
    f32  aim_screen_x, aim_screen_y;
    u32  buttons_held, buttons_down;
} SimInput;

/* M1 aim basis (data-model §8): bounded IR screen coords are pixels with the
 * origin at the top-left of a 1024×768 virtual screen. The platform copies
 * ir.x/ir.y verbatim; the screen center maps to the player and the extremes
 * map onto the ground plane ±(AIM_REACH_FRACTION × world_half_size) away. */
#define AIM_SCREEN_CENTER_X 512.0f
#define AIM_SCREEN_CENTER_Y 384.0f
#define AIM_SCREEN_HALF_W   512.0f
#define AIM_SCREEN_HALF_H   384.0f
#define AIM_REACH_FRACTION  0.5f

/* SimInput button bit for the context-sensitive gather/stoke action
 * (PRD §3: A button). Mirrors WPAD_BUTTON_A = 0x0008 without pulling
 * wiiuse into core; platform copies the raw WPAD mask verbatim. */
#define SIM_BUTTON_INTERACT 0x0008u

/* Advance the simulation by exactly one 1/60 s tick. Fixed internal order
 * (M4 research D11): elephant tick → derived campfire light → input ring push
 * → player movement/aim → spark update → gather/stoke action → derived light
 * refresh → flashlight cone + enemy update → audio update → visible set
 * (player id 0 + alive enemy ids) → telemetry. Pure: depends only on the two
 * states + input. */
void sim_tick(ElephantState *elephant, GoldfishContext *goldfish,
              const SimInput *input);

#endif /* NF_CORE_SIM_H */
