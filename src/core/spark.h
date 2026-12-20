/* spark.h — deterministic spark burst + particle update (M3, FR-019).
 *
 * Goldfish-only: every function here writes GoldfishContext.sparks /
 * spark_head and reads BalanceConfig; no function takes or touches
 * ElephantState. The burst is a pure function of the pool state and the
 * tick counter (no wall clock, no libc rand), so identical runs produce
 * bit-identical spark pools.
 */
#ifndef NF_CORE_SPARK_H
#define NF_CORE_SPARK_H

#include "balance_config.h"
#include "goldfish_ctx.h"

/* Emit BalanceConfig.spark_burst_count particles into the ring pool,
 * advancing spark_head modulo MAX_PARTICLES (oldest slots overwritten).
 * Count and lifetimes come from BalanceConfig. Writes only `gc`. */
void spark_emit_burst(GoldfishContext *gc, const BalanceConfig *cfg);

/* Advance every active particle by one fixed tick: decrement life, integrate
 * position/velocity under cfg->spark_gravity, deactivate at life <= 0. */
void spark_update(GoldfishContext *gc, const BalanceConfig *cfg);

/* Number of currently active spark slots (test/HUD helper). */
u32 spark_active_count(const GoldfishContext *gc);

#endif /* NF_CORE_SPARK_H */
