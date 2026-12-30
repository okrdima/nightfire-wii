/* platform_capture.h - M7 deterministic capture build hook (contract §7).
 *
 * Under -DNF_CAPTURE, main.c replaces platform_input_poll() with the scripted
 * timeline platform_capture_input(), a pure function of the tick number
 * (research D15). The shipping build never defines NF_CAPTURE. */
#ifndef NF_PLATFORM_CAPTURE_H
#define NF_PLATFORM_CAPTURE_H

#include "sim.h"

#ifdef NF_CAPTURE
void platform_capture_input(u64 tick, SimInput *out);
#endif

/* M9 diagnostic bundle close-up windows (T024/T025, platform_render only).
 * Expressed in playing-session telemetry ticks, which equal
 * (sim_tick - 40) during the first Chill run before its pause/restart:
 *   bundle 0 sim ticks [70,90)   -> telemetry [30,50)
 *   bundle 1 sim ticks [121,141) -> telemetry [81,101)
 *   bundle 2 sim ticks [231,251) -> telemetry [191,211)
 *   bundle 3 sim ticks [291,311) -> telemetry [251,271) */
#define M9_CLOSEUP_0_PLAY_START 30u
#define M9_CLOSEUP_0_PLAY_END   50u
#define M9_CLOSEUP_1_PLAY_START 81u
#define M9_CLOSEUP_1_PLAY_END   101u
#define M9_CLOSEUP_2_PLAY_START 191u
#define M9_CLOSEUP_2_PLAY_END   211u
#define M9_CLOSEUP_3_PLAY_START 251u
#define M9_CLOSEUP_3_PLAY_END   271u

/* Stage 3 theft close-up window in the appended Survival session (fourth
 * PLAYING session under NF_CAPTURE_M9): telemetry ticks [520,540) cover the
 * first catch theft at sim tick 10745 (carried 3->2) and STOLEN! feedback. */
#define M9_S3_CLOSEUP_THEFT_PLAY_START 520u
#define M9_S3_CLOSEUP_THEFT_PLAY_END   540u

#endif /* NF_PLATFORM_CAPTURE_H */