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
    f32  accel_x, accel_y, accel_z; /* M6: Wiimote gforce, g units      */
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

/* Core button masks mirror raw WPAD bits (M6 research D3); platform copies
 * the raw WPAD mask verbatim. */
#define SIM_BUTTON_INTERACT 0x0008u                    /* A                 */
#define SIM_BUTTON_DASH     (0x0004u | 0x00010000u)    /* B or Nunchuk Z    */
#define SIM_BUTTON_PAUSE    (0x1000u | 0x0080u)        /* + or Home         */
#define SIM_BUTTON_UP       0x0800u                    /* D-pad Up          */
#define SIM_BUTTON_DOWN     0x0400u                    /* D-pad Down        */
#define SIM_BUTTON_LEFT     0x0100u                    /* D-pad Left        */
#define SIM_BUTTON_RIGHT    0x0200u                    /* D-pad Right       */

/* Advance the simulation by exactly one 1/60 s tick. Fixed internal order
 * (M6 data-model §9 + M9 core-api §5): flow gate → elephant tick → prop
 * respawn → derived campfire light → input ring push → player movement/aim
 * → controls (dash/swing) → spark update → gather/stoke action → derived
 * light refresh → theft timers + enemy update + contact latch + theft +
 * harass drain (only while !session_over) → audio update → visible set →
 * telemetry → game-over check. Pure: depends only on the two states + input. */
void sim_tick(ElephantState *elephant, GoldfishContext *goldfish,
              const SimInput *input);

#endif /* NF_CORE_SIM_H */
