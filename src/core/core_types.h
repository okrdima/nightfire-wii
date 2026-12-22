/* Core scalar aliases (standard C11 only — FR-003).
 *
 * These are type-identical to libogc's u8/u16/u32/u64/f32 typedefs, so the
 * platform layer may include this header and gccore.h in the same TU (C11
 * permits identical typedef redefinition).
 */
#ifndef NF_CORE_TYPES_H
#define NF_CORE_TYPES_H

#include <stdint.h>

typedef int8_t   s8;
typedef int16_t  s16;
typedef int32_t  s32;
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float    f32;

#endif /* NF_CORE_TYPES_H */
