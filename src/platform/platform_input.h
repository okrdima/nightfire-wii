/* platform_input.h — WPAD → SimInput translation (contracts/platform-interface.md).
 *
 * Hardware I/O stays in src/platform/. The deadzone is NOT applied here: it
 * lives in BalanceConfig and is executed by core (research D7), so it stays
 * host-testable.
 */
#ifndef NF_PLATFORM_INPUT_H
#define NF_PLATFORM_INPUT_H

#include "sim.h"

/* Poll all pads once and fill `out`. Pure translation; no gameplay logic. */
void platform_input_poll(SimInput *out);

#endif /* NF_PLATFORM_INPUT_H */
