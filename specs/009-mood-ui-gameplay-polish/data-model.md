# Data Model: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Date**: 2026-12-28
**Status**: Planned

M9 keeps `ElephantState` (1268 bytes) and the save format unchanged, makes
three deliberate, documented EGM shape changes, and extends pure visual/decor
helpers plus presentation-only platform state:

| Shape | M8 | M9 | Reason |
|-------|----|----|--------|
| `BalanceConfig` | 212 bytes | **220 bytes** | append `theft_protection_ticks`, `feedback_flash_ticks` |
| `GoldfishContext` | 5992 bytes | **6016 bytes** | append transient 24-byte `FeedbackState` at offset 5988 (+4 tail pad) |
| `EnemyTickResult` | 12 bytes | **16 bytes** | add `player_catch`, `catch_slot` (fields reordered, names unchanged) |
| `FeedbackState` | — | **24 bytes** | transient theft/cooldown/feedback timers + counters |
| `VisualPalette` | 128 bytes (32 roles) | **144 bytes** (36 roles) | append 4 visual roles |
| `DecorInstance` | 20 bytes | **20 bytes** (unchanged) | `MAX_DECOR` grows 160 → 192 |

All new gameplay rules are pure core C11 functions over explicit state
(`theft.c/.h`, extended `enemy.c`, extended `wood_gathering.c`). All new
visual/decor layout rules are pure core helpers. Platform code reads EGM
through `const` pointers only, never writes EGM state, never allocates heap,
and never calls `CoreRng` or a wall clock for presentation.

---

## 1. State Classification (Elephant-Goldfish Check)

| Data | Classification | Owner | Lifecycle |
|------|----------------|-------|-----------|
| `ElephantState` (1268 B) | Persistent world/session state | `src/core/elephant_state.*` | Created by `elephant_state_init` / `game_flow_start_session`; untouched shape |
| `BalanceConfig` tunables (220 B) | Persistent config stored inside `ElephantState` / returned by value | `balance_config_default()`, `balance_config_for_mode()` | Session copy; `ElephantState` size stays 1268 |
| `GoldfishContext` + `FeedbackState` (6016 B) | Per-session transient context | `src/core/goldfish_ctx.*`, `theft.c`, `wood_gathering.c` | Zeroed by `goldfish_ctx_init` (with one documented sentinel); never serialized |
| Enemy catch fields in `EnemyTickResult` | Pure per-step value | `src/core/enemy.c` | Returned by value; not stored |
| Save file (v1/v2 codec) | Persistent | `save_codec.*` | **Unchanged layout/version/behavior** |
| `VisualPalette` (144 B) | `static const` `.rodata` | `src/core/visual_theme.c` | Immutable; 4 roles appended |
| `DecorInstance[192]` | Presentation-only generated array | `PlatformVisualState` in `src/platform/platform_render.c` (`.bss`, 3,840 B) | Regenerated once from `(world_seed, half, props, cap)`; never EGM |
| Camera/UI/atmosphere/framing values | Presentation-only | `src/platform/platform_render.c`, `platform_models.c` | Derived read-only from `anim_tick` + EGM each frame/tick |
| Capture scripts (`NF_CAPTURE_M9`, `NF_FORCE_FALLBACK`) | Diagnostic-only build | `src/platform/platform_capture.c`, `Makefile` | Compiled out of shipping; never writes EGM directly |

No M9 code writes `ElephantState` outside the existing sanctioned transitions
(`elephant_state_*`, `game_flow_start_session`, and `wood_pickup`/`wood_stoke`
mutating props/fuel). `GoldfishContext` is mutated only by core simulation
helpers (`sim.c`, `wood_gathering.c`, `theft.c`, existing controls/audio/spark
updates). Presentation never assigns to either struct.

---

## 2. `BalanceConfig` — Defaults, Mode Presets, M9 Tunables

### 2.1 Layout

Existing 212 bytes keep their field order and values unless listed in §2.2/
§2.3. Two `u32` fields are appended after `swing_debounce_ticks`:

```c
typedef struct BalanceConfig {
    /* ... existing M1–M6 fields, unchanged order ... */
    u32 swing_debounce_ticks;       /* 18u    0.3 s at 60 Hz      */

    /* M9 additions (appended; 212 -> 220 bytes). */
    u32 theft_protection_ticks;     /* 120u   2.0 s at 60 Hz      */
    u32 feedback_flash_ticks;       /* 30u    0.5 s at 60 Hz      */
} BalanceConfig;
```

| Field | Offset (relative, verified) | Default | Notes |
|-------|-----------------------------|---------|-------|
| `theft_protection_ticks` | 212 | `120u` | Window after a successful theft during which no further theft occurs; next catch can steal at tick `T + 120` or later |
| `feedback_flash_ticks` | 216 | `30u` | Display duration for pickup (`+1 WOOD`), stoke (`STOKED`) and theft (`STOLEN!`) HUD feedback |
| `sizeof(BalanceConfig)` | — | **220** | Was 212 |

`swing_debounce_ticks` comment/doc text updates only; its value (`18u`) and
all other fields are unchanged except the tuning values in §2.2.

### 2.2 Defaults / Mode Presets — Before and After

`balance_config_default()` returns the Survival preset; `game_mode.c`
overrides for Chill/Hardcore and leaves the remaining values inherited. Only
the following tunables change:

| Tunable | M8 Survival (default) | M9 Survival (default) | M8 Chill | M9 Chill | M8 Hardcore | M9 Hardcore |
|---------|----------------------:|----------------------:|---------:|---------:|------------:|------------:|
| `base_drain_per_sec` | 1.0 | **0.85** | 0.5 | **0.40** | 1.5 | **1.60** |
| `difficulty_factor` | 0.05 | **0.035** | 0.025 | **0.020** | 0.075 | **0.090** |
| `enemy_count` | 3 | **4** | 0 | **0** | 8 | **10** |
| `enemy_approach_rate_min` | 0.15 | **0.20** | 0.15 | **0.20** (inherited default; unused with 0 enemies) | 0.25 | **0.35** |
| `enemy_approach_rate_max` | 2.0 | **2.20** | 2.0 | **2.20** (inherited default; unused with 0 enemies) | 2.5 | **2.80** |
| `theft_protection_ticks` | — | **120u** | — | **120u** (inherited) | — | **120u** (inherited) |
| `feedback_flash_ticks` | — | **30u** | — | **30u** (inherited) | — | **30u** (inherited) |

Mode preset implementation detail: Chill overrides only
`base_drain_per_sec = 0.40f`, `difficulty_factor = 0.020f`, `enemy_count = 0u`.
Hardcore overrides only `base_drain_per_sec = 1.60f`,
`difficulty_factor = 0.090f`, `enemy_count = 10u`,
`enemy_approach_rate_min = 0.35f`, `enemy_approach_rate_max = 2.80f`.
Both inherit the Survival default's M9 tunables and approach rates unless
overridden. Mode metadata strings (`game_mode_info`) are unchanged.

**Explicitly unchanged tunables**: `tick_hz 60`, `analog_deadzone 0.15`,
`player_speed_units_per_sec 8.0`, `world_half_size 30.0`,
`fuel_start/min/max 100/0/100`, campfire light max radius/intensity 18.0/1.0,
`carry_limit 3`, `stoke_min/max 15/30`, `pickup_range 2.5`,
`stoke_range 3.0`, `carry_slow_per_prop 0.10`, prop scatter block,
spark block, `enemy_spawn_min/max_radius 20/28`,
`enemy_reach_radius 1.5`, `enemy_light_mode 0`, `enemy_worst_case_sec 60`,
flashlight block, audio thresholds/intervals/ambience, controls block.

### 2.3 Derived Pacing Pins (verification targets, not stored)

No-input, enemy-free static fuel drain (`0.85t + 0.0175t² = 100` etc.):

| Mode | Analytic time to empty | Discrete 60-tick idle fuel (float sim) |
|------|-----------------------:|---------------------------------------:|
| Survival | ~55.1 s | **99.132797** (`~99.13`) |
| Chill | ~82.0 s | **99.590172** (`~99.59`) |
| Hardcore | ~32.6 s | **98.355751** (`~98.36`) |

M8 default 60-tick idle was `98.9754` (`1.0/0.05`); the M9 Survival default
yields `99.132797` (`0.85/0.035`), and the longer-term curve still reaches
empty ~55.1 s. These values are pinned by host tests and not used at runtime.

---

## 3. Enemy Catch Result (`enemy.h`)

### 3.1 Layout

`EnemyTickResult` is reordered so the new fields fit in **16 bytes**; all
fields are accessed by name in existing tests/code:

```c
typedef struct EnemyTickResult {
    u32 alive_count;    /* alive enemies after the step */
    u32 harass_count;   /* alive enemies within reach of the player after step */
    u32 catch_slot;     /* lowest alive slot within reach of player; 0xFFFFFFFFu none */
    u8  contact;        /* 1 if any alive enemy within reach of campfire at fuel <= fuel_min */
    u8  player_catch;   /* 1 if any alive enemy is within reach of the player */
    u8  pad[2];         /* explicit padding; zero */
} EnemyTickResult;      /* sizeof == 16; was 12 */
```

| Field | Meaning |
|-------|---------|
| `alive_count`, `harass_count`, `contact` | Semantics unchanged from M4; computed after movement on final positions |
| `player_catch` | `1` iff at least one alive enemy satisfies `(e->x - player_x)² + (e->z - player_z)² <= enemy_reach_radius²` (inclusive) on its final position this tick; independent of fuel/campfire contact |
| `catch_slot` | Lowest alive enemy slot index `i` satisfying the catch condition; `0xFFFFFFFFu` (`ENEMY_NO_SLOT`/literal) when none |
| `pad[2]` | Always zero-filled |

### 3.2 Rules

- Detection runs inside `enemy_update` after final position clamp/repulsion;
  destroyed/light-destroyed slots (`alive == 0`) never catch or harass.
- Inclusive reach uses the existing `enemy_reach_radius` (1.5) radius.
- Catch is independent of `contact` (campfire game-over latch) and of fuel;
  `contact` still requires `fuel <= fuel_min`.
- If multiple enemies are in range, the lowest alive slot index wins; the
  selection is recomputed each tick deterministically from state.
- `EnemyTickResult` zero/init: all fields zero except `catch_slot` set to
  `0xFFFFFFFFu` on no-catch and early-return paths.

---

## 4. `FeedbackState` and `GoldfishContext` (`goldfish_ctx.h`)

### 4.1 Appended Struct and Layout

`GoldfishContext` keeps all existing fields/order. Current `controls` occupies
offset 5980..5987; the new `feedback` field is appended at offset **5988** and
`sizeof(GoldfishContext)` grows 5992 → **6016** (4 bytes tail padding for
8-byte struct alignment after the 24-byte field):

```c
typedef struct FeedbackState {
    u32 theft_cooldown_ticks; /* remaining protection window; 0 = armed */
    u32 theft_flash_ticks;    /* remaining STOLEN! display ticks */
    u32 pickup_flash_ticks;   /* remaining +1 WOOD display ticks */
    u32 stoke_flash_ticks;    /* remaining STOKED display ticks */
    u32 total_stolen;         /* successful thefts this session */
    u32 last_theft_enemy;     /* slot of last thief; 0xFFFFFFFFu = none */
} FeedbackState;              /* sizeof == 24 */

typedef struct GoldfishContext {
    /* ... existing M1–M6 fields, unchanged order/offsets ... */
    ControlsState controls;   /* offset 5980..5987 */
    FeedbackState feedback;   /* offset 5988..6011 (M9; transient) */
    /* 4 bytes tail padding at 6012..6015, zero from init */
} GoldfishContext;            /* sizeof == 6016; was 5992 */
```

| Field | Offset within `FeedbackState` | Initial value after `goldfish_ctx_init` |
|-------|------------------------------:|-----------------------------------------|
| `theft_cooldown_ticks` | 0 | `0` |
| `theft_flash_ticks` | 4 | `0` |
| `pickup_flash_ticks` | 8 | `0` |
| `stoke_flash_ticks` | 12 | `0` |
| `total_stolen` | 16 | `0` |
| `last_theft_enemy` | 20 | `0xFFFFFFFFu` |

### 4.2 Init Postcondition

`goldfish_ctx_init()` still `memset(gc, 0, sizeof *gc)` (clearing every prior
session value and padding) and then sets
`gc->feedback.last_theft_enemy = 0xFFFFFFFFu`. No other field is non-zero.
The existing zero-init/memcmp test must be updated deliberately: build the
expected zero-filled context and set `last_theft_enemy = 0xFFFFFFFFu`, or
compare all bytes except that sentinel and assert the sentinel separately.

### 4.3 Timer Semantics

All four timer fields (`theft_cooldown_ticks`, `theft_flash_ticks`,
`pickup_flash_ticks`, `stoke_flash_ticks`) are tick counters decremented by 1
when non-zero at the start of the playing enemy step (step 3g, once per
`sim_tick` that reaches simulation):

- They tick **only while `GAME_SCREEN_PLAYING`**. The M6 flow gate freezes the
  entire simulation on pause/game-over, so timers do not advance there.
- `goldfish_ctx_init` (new session/restart via `game_flow_start_session`)
  resets all timers/counters to initial values.
- `total_stolen` and `last_theft_enemy` are cumulative for the session; they
  are not decremented.
- Decrement happens **before** theft evaluation, so a cooldown set to `120`
  at tick `T` reaches `0` at tick `T + 120` and permits theft on that tick.

---

## 5. Theft State Machine and Tick Order (`theft.c/.h`)

### 5.1 Rule Table

Called from `sim_tick` step 3g after `enemy_update` and the contact latch,
before `audio_update`/visible-set/telemetry/game-over. The flow gate has
already ensured PLAYING; a tick whose contact latch just set `session_over`
does not steal.

| Condition (in order) | Outcome |
|----------------------|---------|
| Timers: non-zero fields decrement by 1 each playing tick | Timers tick even if no catch |
| `session_over != 0` after contact latch | No theft, no cooldown arm, no audio/feedback; enemy step is done |
| `player_catch == 0` | No theft |
| `theft_cooldown_ticks > 0` (after decrement) | No theft; no feedback re-arm; overlapping enemies cannot steal |
| `carried_count == 0` | No theft; no feedback; cooldown not armed/re-armed; `total_stolen`/`last_theft_enemy` unchanged |
| `player_catch != 0 && theft_cooldown_ticks == 0 && carried_count > 0` | **Steal exactly one stick**: LIFO pop (`carried_count--`; `carried_kinds[carried_count] = 0`); `theft_cooldown_ticks = cfg->theft_protection_ticks`; `theft_flash_ticks = cfg->feedback_flash_ticks`; `total_stolen++`; `last_theft_enemy = er.catch_slot`; emit `AUDIO_CUE_THEFT` intensity `1.0f` into the core event ring |

Guarantees:
- Never steals below zero; one stick per catch/protection window; with the
  default 120-tick window next theft is at tick `T + 120` or later.
- Overlapping enemies in the same tick or later ticks in the window produce at
  most one stolen stick.
- Deterministic: selection is `min(catch_slot)` from `enemy_update`; state is
  tick-based, no wall clock/`CoreRng`/heap.
- Same-tick interaction ordering: interact (step 3e) runs before enemy/theft
  (step 3g). A stick picked up same tick can be stolen same tick; a stoke
  reducing carried count is already reflected; pickup/stoke/fire-out audio
  events are emitted before a same-tick THEFT event because interact emits
  before `audio_update`/theft.
- Pause/game-over: flow gate returns before step 3g → timers, theft, cooldown
  and feedback freeze; restart resets via `goldfish_ctx_init`.

### 5.2 API Surface (target)

`src/core/theft.h`:
- `void theft_timers_tick(GoldfishContext *gc);` — decrement the four timers
  (called at start of step 3g; pure/transient).
- `void theft_step(ElephantState *es, GoldfishContext *gc, const EnemyTickResult *er);`
  — apply the table above (reads `es->balance`, `es->carried_count` via `gc`,
  writes `gc->carried_count/kinds/feedback/audio_events`). Returns nothing;
  tests inspect state/events. (If implementation chooses a result struct,
  behavior stays identical; contract pins inputs/outputs above.)
- `u32 theft_flash_active(const GoldfishContext *gc);` and/or feedback
  selection helper as needed (read-only); exact naming is internal to core.

No other module mutates `FeedbackState` except `theft.c`, `wood_gathering.c`
(pickup/stoke flash fields), and `goldfish_ctx_init`.

---

## 6. Interaction Target and Feedback Hooks (`wood_gathering.h`)

### 6.1 Types

```c
typedef enum WoodInteractAction {
    WOOD_ACTION_NONE = 0,
    WOOD_ACTION_PICKUP,
    WOOD_ACTION_STOKE
} WoodInteractAction;

#define WOOD_NO_PROP_INDEX 0xFFFFFFFFu

typedef struct WoodInteractTarget {
    u32 action;       /* WoodInteractAction value */
    u32 prop_index;   /* selected StaticProp index or WOOD_NO_PROP_INDEX */
    f32 x, z;         /* target world position (campfire 0,0 for STOKE) */
    const char *prompt; /* presentation string or NULL */
} WoodInteractTarget;
```

### 6.2 `wood_interact_target` Rules

```c
void wood_interact_target(const ElephantState *es,
                          const GoldfishContext *gc,
                          f32 player_x, f32 player_z,
                          WoodInteractTarget *out);
```

Always zero-fills `out` first (if non-NULL); never mutates `es`/`gc`. Null
arguments are defensive no-ops (out remains zeroed/`WOOD_NO_PROP_INDEX` if
possible; tests cover normal args). Selection mirrors the interact action:

| Priority | Condition | `action` | `prop_index` | `x,z` | `prompt` |
|----------|-----------|----------|--------------|-------|----------|
| 1 | `gc->carried_count > 0 && wood_near_campfire(es, px, pz)` | `WOOD_ACTION_STOKE` | `WOOD_NO_PROP_INDEX` | `0.0f, 0.0f` | `"A: STOKE"` |
| 2a | nearest active prop within inclusive `pickup_range` (`d² <= r²`), lowest index wins ties, and `carried_count < min(carry_limit, MAX_CARRIED)` | `WOOD_ACTION_PICKUP` | selected index | prop `x,z` | `"A: PICK UP"` |
| 2b | same nearest active prop but at carry cap | `WOOD_ACTION_NONE` | selected index | prop `x,z` | `"CARRY FULL"` |
| 3 | otherwise | `WOOD_ACTION_NONE` | `WOOD_NO_PROP_INDEX` | `0.0f, 0.0f` | `NULL` |

### 6.3 Pickup/Stoke Feedback

- Successful `wood_pickup` (existing state transition) additionally sets
  `gc->feedback.pickup_flash_ticks = es->balance.feedback_flash_ticks`.
- Successful `wood_stoke` (one stick consumed, including when fuel is clamped
  at max) additionally sets
  `gc->feedback.stoke_flash_ticks = es->balance.feedback_flash_ticks`.
- No-op calls (out of range/no wood) do not set flash timers.
- Existing pickup/stoke audio events, stoke sparks, LIFO behavior, and counts
  are unchanged.

### 6.4 Presentation Strings (owned by platform)

| Event/state | Displayed text | Where |
|-------------|----------------|-------|
| Target PICKUP | `A: PICK UP` | prompt slot centered above compass (~`y=392`, scale 2, cream) |
| Target STOKE | `A: STOKE` | same prompt slot |
| Target at cap | `CARRY FULL` | same prompt slot (accent/muted warning) |
| Pickup flash (`pickup_flash_ticks > 0`) | `+1 WOOD` | feedback slot centered above prompt (~`y=366`, scale 2, accent) |
| Stoke flash (`stoke_flash_ticks > 0`) | `STOKED` | feedback slot |
| Theft flash (`theft_flash_ticks > 0`) | `STOLEN!` | feedback slot (accent/urgent) |

If multiple flash timers are active simultaneously (e.g. pickup then theft
same tick), the feedback slot shows one string with deterministic priority
**`STOLEN!` > `STOKED` > `+1 WOOD`**. Prompt/feedback never overlap the
compass (`cy=432`), carried readout (bottom-left), or top HUD rows.

---

## 7. Carried Bundle Mapping (`visual_motion.h`)

`u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit)`:

| Condition | Output |
|-----------|--------|
| `carried_count == 0` or `carry_limit == 0` | `0` (bundle fully hidden) |
| Otherwise clamp `carried = min(carried_count, carry_limit)` | — |
| `carry_limit <= 4` | `min(carried, 4)` = exact count; default limit 3 → `0→0, 1→1, 2→2, 3→3`, `(99,3)→3`, `(5,3)→3`, `(1,4)→1, (4,4)→4` |
| `carry_limit > 4` | `1 + ((carried - 1) * 3) / (carry_limit - 1)` → `1..4`; limit 8: `1→1, 2→1, 3→1, 4→2, 5→2, 6→3, 7→3, 8→4`, `(99,8)→4` |
| Edge limits | `(1,1)→1`, `(5,0)→0`, `(0,8)→0`; result always in `[0,4]` |

Integer math only (`u64` multiply for large limits before division), pure and
identical host/Wii. The hero bundle is derived read-only each frame from
`gc->carried_count` and `es->balance.carry_limit`, tinted per visible stick
from `carried_kinds[]`; it updates automatically after pickup/stoke/theft/
restart/mode change and is fully hidden at 0. M8's old formula is replaced
deliberately; M8 tests for `(4,8)→2` stay valid, while default-limit tests
expecting 4 sticks for 3 carried are updated.

---

## 8. Palette Extension (`visual_theme.h/.c`)

Existing roles 0..31 keep exact RGBA bytes and values. Four roles are appended
before `VISUAL_ROLE_COUNT`:

```c
typedef enum VisualRole {
    /* 0..31 existing M7/M8 roles, values unchanged */
    VISUAL_ROLE_SMOKE,            /* 31: 0x6B707AFF */

    /* M9 additions (appended). */
    VISUAL_ROLE_FOREST_RIDGE,     /* 32: 0x0E1A20FF */
    VISUAL_ROLE_UNDERSTORY,       /* 33: 0x1C3A2AFF */
    VISUAL_ROLE_PICKUP_CUE,       /* 34: 0xE9D3A1FF */
    VISUAL_ROLE_UI_PANEL_EDGE,    /* 35: 0x8C4A28FF */
    VISUAL_ROLE_COUNT             /* 36 */
} VisualRole;
```

| Role | Value | Use |
|------|-------|-----|
| `VISUAL_ROLE_FOREST_RIDGE` | `0x0E1A20FF` | Distant ridge/layered conifer silhouettes (fog-faded, darkest blue-black green) |
| `VISUAL_ROLE_UNDERSTORY` | `0x1C3A2AFF` | Ferns/low understory foliage, distinct from pine tones |
| `VISUAL_ROLE_PICKUP_CUE` | `0xE9D3A1FF` | Pale cut ends/highlight cue on active pickable wood |
| `VISUAL_ROLE_UI_PANEL_EDGE` | `0x8C4A28FF` | Warm ember border for unselected UI panels/cards/rows |

`VISUAL_ROLE_COUNT == 36`, `sizeof(VisualPalette) == 144` bytes.
`visual_color`/`visual_mix_rgba`/`visual_scale_rgba` semantics unchanged
(invalid role returns `NIGHT_VOID`).

---

## 9. Decoration Layout Extension (`decor_layout.h/.c`)

### 9.1 Constants, Kinds, Struct

```c
#define MAX_DECOR 192
#define DECOR_TARGET_COUNT 180
#define DECOR_PINE_RING_COUNT 48
#define DECOR_PINE_RING_MIN_FRAC 0.68f
#define DECOR_PINE_RING_MAX_FRAC 0.94f
#define DECOR_MID_PINE_COUNT 36
#define DECOR_MID_PINE_MIN_FRAC 0.42f
#define DECOR_MID_PINE_MAX_FRAC 0.68f
#define DECOR_RIDGE_COUNT 24
#define DECOR_RIDGE_MIN_FRAC 0.98f
#define DECOR_RIDGE_MAX_FRAC 1.35f
#define DECOR_RIDGE_MIN_SPACING 3.0f
#define DECOR_INNER_CLEAR_RADIUS 6.0f
#define DECOR_PROP_CLEARANCE 2.5f
#define DECOR_MIN_SPACING 1.6f
#define DECOR_EDGE_MARGIN 1.0f
#define DECOR_MAX_ATTEMPTS 24

typedef enum DecorKind {
    DECOR_PINE = 0,
    DECOR_BUSH,
    DECOR_ROCK,
    DECOR_GRASS,
    DECOR_MUSHROOM,
    DECOR_LANTERN,
    DECOR_FALLEN_LOG,     /* M8 */
    DECOR_FERN,           /* M9 addition */
    DECOR_RIDGE,          /* M9 addition */
    DECOR_KIND_COUNT      /* == 9 */
} DecorKind;

typedef struct DecorInstance { /* unchanged 20 bytes */
    f32 x, z;
    f32 yaw_deg;
    f32 scale;
    u8  kind;
    u8  variant;
    u8  active;
    u8  pad;
} DecorInstance;
```

`MAX_DECOR` 160→192, `DECOR_TARGET_COUNT` 144→180, `DECOR_KIND_COUNT` 7→9;
`DecorInstance` stays 20 bytes; platform storage becomes 192 × 20 = **3,840
bytes** in `.bss`.

### 9.2 Placement Phases (in order, deterministic)

`decor_layout_generate(out, cap, world_seed, world_half_size, props,
prop_count)` keeps its signature and edge handling (`out==NULL`/`cap==0` → 0;
`props==NULL` → prop_count 0; `prop_count > MAX_PROPS` clamped; zero-fills
`out[0..cap)`; never writes outside `out[0..cap)`). `target = min(cap, 180)`.

Slots are filled in phase order using a running active count; the ranges
below show the full-target budget per phase (if a phase places fewer than its
budget because of blocking, later phases continue from the next free slot).

| Phase | Slots (if capacity) | Count / kind | Radius | Rules |
|-------|---------------------|--------------|--------|-------|
| A — outer pine ring | 0..47 | 48 `DECOR_PINE` (unchanged M8 sector/jitter method) | `0.68..0.94 * half` | Bounds/keep-out/prop/spacing unchanged; menu (`props==NULL`) places all 48 for project seed |
| B — mid pine wall | 48..83 | 36 `DECOR_PINE`, varied height/scale/kind variant | `0.42..0.68 * half` (~12.6..20.4 at half=30) | Deterministic 40-sector angular layout skipping 4 cardinal sectors (indices 0,10,20,30) to preserve cardinal lane windows; same bounds/keep-out/prop-clearance/spacing rules; retry up to `DECOR_MAX_ATTEMPTS` |
| C — distant ridge | 84..107 | 24 `DECOR_RIDGE` | `0.98..1.35 * half` (outside playable bounds; max 40.5 at half=30) | Exempt from playable bounds/keep-out/prop clearance/`1.6` spacing; own determinism: hash-varied angle/scale/variant around full circle, pair spacing `>= 3.0`, no overlap with playable placement requirements; retry within phase |
| D — mixed scatter | 108..179 | remaining up to 72 entries incl. `DECOR_FERN`; lantern cap 4 total | existing bands | Outer band: pines, bushes, rocks, fallen logs, grass, ferns, mushrooms, lanterns. Mid band: bushes, rocks, fallen logs, grass, ferns, mushrooms, lanterns. Inner band (`r < 0.38 * half`, ≥ clear radius): grass, ferns, mushrooms, low rock variants only — no pines, logs, tall clutter. Same bounds/keep-out/prop-clearance/spacing/retries |

### 9.3 Invariants

| Property | Contract |
|----------|----------|
| Determinism | Same `(world_seed, world_half_size, props, prop_count, cap)` → byte-identical `out`; different seeds vary deterministically |
| Non-ridge bounds | Every active non-ridge instance within `[-half+1, half-1]` on both axes (`DECOR_EDGE_MARGIN 1.0`) |
| Ridge annulus | Every active `DECOR_RIDGE` has radius in `[0.98, 1.35] * half`, with pair spacing `>= 3.0`; only ridge kind may exceed playable bounds |
| Fire keep-out | Every active non-ridge instance has `x² + z² >= 6.0²` |
| Prop clearance | Every active non-ridge instance is at least `2.5` from every active `StaticProp` |
| Spacing | Every pair of active non-ridge instances is at least `1.6` apart (ridge pairs use `3.0`; ridge vs non-ridge exempt) |
| Count | `<= min(cap, 180)`; unused entries zero/`active=0`; no write outside `out[0..cap)` |
| Pine rings | Menu (`props==NULL`) keeps complete 48-pine outer ring for the project seed; mid wall uses lane gaps; gameplay may skip blocked instances |
| Kind restrictions | `DECOR_RIDGE` only in ridge phase; `DECOR_FERN` allowed scatter (incl. inner band); inner band remains grass/fern/mushroom/low-rock only; lantern cap 4 |
| Purity | Reads only `StaticProp`; never writes EGM; never calls `CoreRng`; no heap/wall clock; deterministic hash math |

Extended visual ground/backdrop (platform-only, ±44 units vs playable
`world_half_size` 30) seats ridge bases so they do not float; it does not
change gameplay bounds/collision/spawn/fuel/telemetry.

---

## 10. Presentation-Only State (platform, not EGM)

| State | Location | Lifecycle |
|-------|----------|-----------|
| Decor instance array `[MAX_DECOR]` (192) | `PlatformVisualState` (`platform_render.c`, `.bss` 3,840 B) | Regenerated when seed/half/props change; read-only draw |
| Camera position/look/smoothing | `PlatformVisualState` | Derived from `anim_tick`/read-only player; M9 varied menu orbit, gameplay chase, showcase windows (M8 windows retained + wider forest window after tick 600) |
| UI skin/hierarchy strings/positions | Code constants + read-only EGM (`es->mode`, `game_mode_info`, `hud_snapshot`, `wood_interact_target`, `FeedbackState`) | Derived each frame; static styling (no wall clock); no UI state writes to EGM |
| Atmosphere/light/fog/framing constants | `platform_render.c` compile-time constants | Fixed deterministic values; two hardware lights unchanged |
| Pickable cue/highlight | `platform_models_props(ctx, es, gc)` additive/glint derived from `anim_tick` + `wood_interact_target` | Read-only each frame; fallback path stays flat/playable |
| Diagnostic capture timeline | `platform_capture.c` under `NF_CAPTURE`/`NF_CAPTURE_M9`; `NF_FORCE_FALLBACK` diagnostic build | Pure tick→input; compiled out of shipping; never writes EGM |

No presentation state persists to disk; `platform_render_shutdown` releases
descriptors; no heap allocation anywhere in `src/platform/`.

---

## 11. Test Update Matrix and New Coverage

**New suite**: `tests/test_m9_polish.c` (`nf_suite_m9_polish_run()`), declared
and registered last in `tests/test_main.c`.

Coverage to add:
- Layout pins: `sizeof(BalanceConfig)==220`, `sizeof(GoldfishContext)==6016`,
  `sizeof(FeedbackState)==24`, `sizeof(EnemyTickResult)==16`,
  `VISUAL_ROLE_COUNT==36`, `sizeof(VisualPalette)==144`,
  `MAX_DECOR==192`, `DECOR_TARGET_COUNT==180`, `DECOR_KIND_COUNT==9`,
  `sizeof(DecorInstance)==20`, `sizeof(ElephantState)==1268`.
- Palette: all 36 exact values; M7 17 + M8 15 unchanged; new 4 exact.
- Decor: determinism, non-ridge/ridge invariants, lane gaps, ridge outside
  bounds/only kind beyond bounds, fern inner-band allowed, inner-band rules,
  capacity edges, complete menu outer ring.
- Balance: defaults/presets exact values, 60-tick idle fuel pins, analytic
  time ordering (Chill longest, Hardcore shortest), scripted stoke/evade
  pacing differences, Chill enemy-free.
- Bundle: exact mapping for limits ≤4, proportional mapping for >4, edges,
  monotonicity, `<=4`, default limit 0/1/2/3.
- Interaction target: STOKE precedence, inclusive pickup range, nearest/
  lowest-index tie break, cap result `CARRY FULL` with prop index, none
  case, no mutation, null safety; pickup/stoke flash set only on success.
- Theft/feedback: init sentinel/reset, timers decrement only while playing,
  pause/game-over freeze, cooldown boundary 120 ticks, N>1→N-1, N=0 no-op,
  no negative, one theft per window with overlapping enemies, lowest alive
  slot, destroyed slots excluded, LIFO kind removed, same-tick pickup→theft
  and stoke→theft order, THEFT audio emitted exactly once with intensity 1
  after pickup/stoke/fire-out events, `total_stolen`/`last_theft_enemy`.
- Audio enum: `AUDIO_CUE_THEFT` appended after `AUDIO_CUE_FIRE_OUT`,
  `AUDIO_CUE_COUNT == 5`; existing cue values 0..3 unchanged.
- `EnemyTickResult`: catch independent of fuel/contact, inclusive reach,
  lowest slot, no-catch `catch_slot == 0xFFFFFFFFu`, pad zero, alive_count/
  harass_count/contact unchanged.

Deliberate updates to existing tests (all localized and documented):

| File | Update |
|------|--------|
| `tests/test_egm_state.c` | Defaults `base_drain 0.85`, `difficulty 0.035`, `enemy_count 4`, approach `0.20/2.20`; new tunables `120u/30u`; layout pins `BalanceConfig 220`, `EnemyTickResult 16` (Goldfish 6016); 60-tick default fuel ~99.13; `GoldfishContext` init sentinel exception |
| `tests/test_m4_shadows_audio.c` | `EnemyTickResult` size/fields and any default-derived expectations touched by tuning only; explicit-config tests unchanged |
| `tests/test_m6_game_modes_flow.c` | Mode presets (`Chill 0.40/0.020/0`; `Hardcore 1.60/0.090/10/0.35/2.80`), enemy counts 4/0/10, preset-derived 60-tick fuel/segment pins; explicit-config tests unchanged |
| `tests/test_m7_visual_identity.c` | Palette pins 32→36 roles / 128→144 bytes; decor pins 160→192 / 144→180 / kinds 7→9; existing 32 palette values remain asserted |
| `tests/test_m8_reference_art.c` | Palette pins 36 roles; bundle exact-count expectations (limits ≤4); decor pins 192/180/9 plus ridge/fern behavior; M8 first-32 values and invariants preserved |

All other M1–M8 suites remain unchanged and must pass. Boundary guard expectations
stay `3/3` with no new exception.
