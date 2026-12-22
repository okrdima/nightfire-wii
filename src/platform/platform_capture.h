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

#endif /* NF_PLATFORM_CAPTURE_H */