/* GoldfishContext — per-tick transient context (data-model §6/§7/§8/§9).
 *
 * Re-initialized at every session start; never serialized (FR-005). Fixed-size
 * arrays only: input-history ring, spark ring pool, visible entity list.
 */
#ifndef NF_CORE_GOLDFISH_CTX_H
#define NF_CORE_GOLDFISH_CTX_H

#include <stdbool.h>

#include "audio_events.h"
#include "campfire_light.h"
#include "controls.h"
#include "core_types.h"
#include "game_flow.h"
#include "sim.h" /* SimInput boundary type */

#define MAX_PARTICLES 128
#define MAX_VISIBLE 32
#define INPUT_HISTORY 32
#define MAX_CATCHUP_TICKS 4
#define MAX_CARRIED 8 /* fixed storage bound; BalanceConfig.carry_limit caps it */

typedef struct Spark {
    f32 x, y, z;    /* position        */
    f32 vx, vy, vz; /* velocity        */
    f32 life_sec;   /* remaining life; ≤ 0 ⇒ slot free */
    u8 active;      /* pool occupancy flag */
} Spark;

typedef struct FrameTelemetry {
    u64 tick_index;         /* monotonic ticks since session init */
    u32 overrun_count;      /* frames where catch-up was clamped  */
    u16 catchup_ticks;      /* ticks run in the most recent frame */
    u32 input_dropped_count;/* input samples discarded when clamping */
} FrameTelemetry;

typedef struct PlayerTransform {
    f32 pos_x, pos_z;   /* XZ position (y implicitly 0) */
    f32 yaw;            /* facing angle, driven by IR aim */
    f32 aim_x, aim_z;   /* aim point projected onto the ground plane */
    bool aim_valid;     /* mirrors SimInput.aim_valid after projection */
} PlayerTransform;

/* M9: transient interaction feedback/theft timers (never persisted). */
typedef struct FeedbackState {
    u32 theft_cooldown_ticks; /* remaining protection window; 0 = armed */
    u32 theft_flash_ticks;    /* remaining STOLEN! display */
    u32 pickup_flash_ticks;   /* remaining +1 WOOD display */
    u32 stoke_flash_ticks;    /* remaining STOKED display */
    u32 total_stolen;         /* successful thefts this session */
    u32 last_theft_enemy;     /* slot of last thief; 0xFFFFFFFFu = none */
} FeedbackState;

typedef struct GoldfishContext {
    SimInput        input_history[INPUT_HISTORY]; /* ~0.53 s at 60 Hz (M3 gestures) */
    u32             input_head;                   /* ring write index */
    Spark           sparks[MAX_PARTICLES];        /* ring pool (M3 emission) */
    u32             spark_head;                   /* pool write index */
    u16             visible_entity_ids[MAX_VISIBLE]; /* M1: player id 0 only */
    u16             visible_count;                /* occupancy of the list */
    FrameTelemetry  telemetry;
    PlayerTransform player;
    CampfireLight   campfire_light; /* M2: derived each tick, never persisted */
    u16             carried_kinds[MAX_CARRIED]; /* M3: transient held wood kinds (LIFO) */
    u32             carried_count;              /* M3: 0..min(carry_limit, MAX_CARRIED) */
    /* M4: session-end latch, derived audio bed and core→platform event ring. */
    u8              session_over;               /* 1 once contact at fuel <= fuel_min */
    u8              session_over_pad[3];        /* explicit padding; zero from init  */
    AudioState      audio;                      /* derived each tick, never persisted */
    AudioEvent      audio_events[MAX_AUDIO_EVENTS]; /* core-emitted ring (FR-025)     */
    u32             audio_event_head;           /* ring write index                  */
    u32             audio_event_seq;            /* last assigned sequence (0 none)   */
    /* M6: transient screen/menu flow and control cooldowns (never persisted). */
    GameFlowState   flow;
    ControlsState   controls;
    /* M9: transient feedback/theft timers at offset 5988 (total 6016). */
    FeedbackState   feedback;
} GoldfishContext;

/* Zero/initialize the whole context for a new session. After this call no
 * field from a previous session is observable (spec edge case). */
void goldfish_ctx_init(GoldfishContext *gc);

/* Platform-side frame accounting (called by the tick driver): record how many
 * ticks ran this frame and whether clamping dropped work. Does not advance
 * simulation state. */
void goldfish_record_frame(GoldfishContext *gc, u16 ticks_run, bool overrun);

#endif /* NF_CORE_GOLDFISH_CTX_H */
