# M9 Evidence — Inspiration Mood, UI, Gameplay & View Polish

- **Date:** 2026-12-29
- **Host:** macOS 27.3.1 (26C91), arm64; Apple clang 21.0.0 (clang-2100.5.3.3)
- **devkitPPC:** 16.2.0 (`powerpc-eabi-gcc`), `/opt/devkitpro`
- **Dolphin:** Dolphin 2609b, Qt, Metal backend, JITARM64 SC, HLE audio;
  frame-dump PNGs at 824×480 via CLI with fresh temporary user directories
  (`-u`, `-b -e`, `-C Dolphin.Movie.DumpFrames=True`,
  `-C Dolphin.Movie.DumpFramesSilent=True`, `-C Dolphin.Core.EmulationSpeed=0.0`)
- **Real-Wii status:** **PENDING** — no physical Wii/Nunchuk hardware
  available on this host; never inferred from Dolphin.
- **Before baseline:** accepted M8 captures under
  `specs/008-reference-art-upgrade/captures/` remain unmodified and are reused
  as the before set.

## Stage Order Record

M9 is delivered in three ordered stages with hard gates: Stage 1 (US1 visual
mood/layers/atmosphere/framing) must be accepted before Stage 2 (US2 + US4
UI/mode/bundle) starts; Stage 2 must be accepted before Stage 3 (US3
balance/theft/interaction/feedback) starts. Stage 1 was implemented, captured,
and accepted before any Stage 2 code was written. No commit was made.

---

# Stage 1 Acceptance — Visual Mood, Layers, Atmosphere, Framing

**Status: ACCEPTED** (2026-12-29)

## Stage 1 Gap Review (FR-079 / SC-047) — T008

`specs/009-mood-ui-gameplay-polish/gap-review.md` was created first, comparing
the accepted M8 `s2_*` captures side-by-side against all six
`assets/inspirations/*.jpeg` references across six categories (silhouette
density, fire contrast, composition/framing, background depth, environment
detail/integration, UI integration). Stage 1 gap rows (SD-1..3, FC-1..4,
CF-1..3, BD-1..3, ED-1..2) are marked `resolved` with after-capture references;
UI rows remain `open` for Stage 2/3; ED-3 is `deferred` (fixed-count/no-new-
texture guardrail). References are aesthetic-only and never loaded, shipped, or
copied.

## Stage 1 Tests, Boundary and Builds

- **Host tests:** `env -u DEVKITPPC -u DEVKITPRO make test` ->
  `187 test(s) run, 0 failed, 0 assertion failure(s)` (M9 tests include the
  36-role/144-byte palette pin and the M9 decor pins/phases/ridge/fern/
  capacity/no-outside-writes coverage; M7/M8 deliberate pin updates applied).
- **Boundary guards:** `make check-boundary` ->
  `check-boundary: PASS (3/3 guards)`.
- **Textures unchanged:** `src/platform/platform_textures_data.h` sha256
  `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`
  (20 entries / 67,648 bytes, identical to M8).
- **Wii builds (all five diagnostic/shipping targets built cleanly):**
  - `build/nightfire_wii.dol` (shipping) sha256
    `5a759cd2972888a64c99fe9b032173681fba172f9116966f4593c8a4a91f1751`
  - `build-capture/nightfire_wii_capture.dol` sha256
    `41e2dfc91004c07f7f2f0b0f1fab9b5bda71e30c6bf9bd7422e8e19e7717da16`
  - `build-showcase/nightfire_wii_showcase.dol` sha256
    `d7cca567bc337a8bf23d5c13b7b58d38bbfb4799a1788b6d0ac35afdc0198fef`
  - `build-fallback/nightfire_wii_fallback.dol` sha256
    `90c16a3fa37221e8f70fc4600e002d7514c19f220ade09f1e803a9ab2126525e`
  - `build-m9/nightfire_wii_m9.dol` sha256
    `41e2dfc91004c07f7f2f0b0f1fab9b5bda71e30c6bf9bd7422e8e19e7717da16`
    (Stage 1 scaffold delegates to standard timeline; extended states arrive
    in Stage 2/3).

## Stage 1 Implementation Constants (recorded)

- **Palette:** 36 roles / 144 bytes; roles 0..31 unchanged; appended
  `FOREST_RIDGE=0x0E1A20FF`, `UNDERSTORY=0x1C3A2AFF`,
  `PICKUP_CUE=0xE9D3A1FF`, `UI_PANEL_EDGE=0x8C4A28FF`.
- **Decor layout (`decor_layout.h/.c`):** `MAX_DECOR 192`,
  `DECOR_TARGET_COUNT 180`, `DECOR_KIND_COUNT 9` (`DECOR_FERN=7`,
  `DECOR_RIDGE=8`), 20-byte `DecorInstance`; Phase A 48 outer ring pines
  `[0.68,0.94]*half`; Phase B 36 mid pines `[0.42,0.68]*half` over 40 sectors
  skipping cardinal sectors 0/10/20/30; Phase C 24 `DECOR_RIDGE` in
  `[0.98,1.35]*half` with `DECOR_RIDGE_MIN_SPACING 3.0` exempt from playable
  bounds/keep-out/prop/1.6 spacing; Phase D mixed scatter to remaining target
  (72 at full budget) including `DECOR_FERN`, inner-band kinds
  grass/fern/mushroom/low-rock, lantern cap 4, keep-out `6.0`, prop clearance
  `2.5`, min spacing `1.6`, edge margin `1.0`, attempts 24; zero-fill and
  capacity edges preserved; pure deterministic, no heap/state/RNG/wall clock.
- **Models (`platform_models.c`):** `DECOR_RIDGE` fixed 4 stacked tiers + trunk
  tinted with `FOREST_RIDGE`/misted pine (no glow); `DECOR_FERN` fixed 4–5
  angled blade fins tinted with `UNDERSTORY`/misted pine (no glow); existing 7
  models and safe unknown-kind handling preserved; campfire `CF_EMBER_COUNT
  32`, `CF_SMOKE_COUNT 12`, stones 12 / logs 5 / flame layers 4 / halo
  retained.
- **Renderer (`platform_render.c/.h`):** `PLATFORM_GROUND_VISUAL_HALF_EXTENT
  44.0f` (visual ground; playable `30.0f` unchanged), flat fallback blocks for
  ridge/fern/fallen-log; clear `0x05/0x08/0x12`, fog `0x05080FFF`, linear fog
  `FOG_START_DIST 12.0f` / `FOG_END_DIST 38.0f`, ambient `AMBIENT_NIGHT` scaled
  `190/256`; `DIFFUSE_LIGHT 0xFFB066FF`, `CAMPFIRE_LIGHT_GAIN 0.90f` (max
  channel 0.90, no white clip), flicker salt/min unchanged; `GX_LIGHT0`
  campfire + `GX_LIGHT1` lantern (radius `6.5f`, fraction `0.55f`, min `0.94f`,
  clamped below campfire, black on menu); menu orbit radius `10.2`, height
  `4.7`, look `1.35`, shift `6.0`; gameplay chase height `7.2`, back `10.8`,
  look `0.65`, smoothing `31q8`; showcase retains hero 150/60, enemy 420/30,
  campfire 540/60 and adds forest window start 600 / span 90 / radius `7.8` /
  height `3.4` / look `1.2` (paused ticks 600–659 per standard timeline, so a
  visible playing frame lands at tick 675).
- **Pass order preserved:** opaque (ground, campfire, decor incl. ridge/fern,
  props, hero, enemies) → smoke alpha (12) → additive (32 embers, flames, halo,
  decor lantern glows, hero glow, enemy eyes, sparks) → 2D UI; no mixed vertex
  formats; fallback path unchanged in structure.

## Stage 1 Captures (after set)

All paths under `specs/009-mood-ui-gameplay-polish/captures/`. Before
references are the accepted M8 captures under
`specs/008-reference-art-upgrade/captures/` (`s2_gameplay_chase_frame060/300/
450.png`, `s2_low_fuel_frame2550/2750.png`, `s2_campfire_orbit0..3_frame550..590.png`,
`s2_mode_select_frame020.png`, `s2_pause_frame620.png`, `s2_fallback_*`).

| File | Build | Dolphin frame | Verifies | sha256 |
|------|-------|---------------|----------|--------|
| `m9_s1_mode_select_frame020.png` | capture | 20 | Menu diorama lower/closer: campfire island right of panel, ridge/mid/outer trees, open panel layout preserved | `7e44976f705c50e7a941a0561ef963bba75a7e7919c8f2c836d88e3eb3ec7710` |
| `m9_s1_gameplay_near_normal_frame060.png` | capture | 60 | Normal-fuel chase near fire: warm anchor vs deeper cool night; outer/mid/ridge layers; lanes open; hero + HUD legible | `5a322440a486a92ac186f6e2ca9099729f1e230fbdf371cc0a46981a93cfb3bb` |
| `m9_s1_gameplay_far_normal_frame300.png` | capture | 300 | Normal-fuel chase farther from fire: layered pine walls + ridge silhouettes + understory dressing, grounded ground extent | `c75b4b7ae460e0dd92a582804f46654bd35d86ec3d5469cbae793fb5dffe557c` |
| `m9_s1_gameplay_near_normal_frame450.png` | capture | 450 | Normal-fuel chase near fire: stronger amber pool, dense mid/ridge silhouettes, lantern pool subordinate | `5377993ddbdd7732c3407bc2f09f33f78bae7fb53afcf9a59cb3e8c84886dee4` |
| `m9_s1_campfire_closeup_frame560.png` | showcase | 560 | Campfire close-up: layered flame, 12 stones, logs, 32 embers, 12 smoke puffs, halo; layered forest behind | `858be7c5073c65f453ee3301bdfa7621fa41c6e9f40f9c8b7fc984e83e3bc736` |
| `m9_s1_gameplay_near_lowfuel_frame2400.png` | capture | 2400 | Low-fuel chase near fire (fuel 24): fire remains brightest anchor, coherent dimming, silhouettes readable | `e3e61218dca147d73dabd40cde27deb9af2b4bde7d001c50ef2536a5bcdc7e57` |
| `m9_s1_gameplay_far_lowfuel_frame2465.png` | capture | 2465 | Low-fuel chase far from fire (fuel 21): dimmed fire/ember/smoke, no bloom/white clip, no black-out | `3e174eafae586976a7d5e537c18d62934da6f3b119e059decc6607ce7ff9fe61` |
| `m9_s1_showcase_forest_frame675.png` | showcase | 675 | New wider campfire/forest window: fire centered in forest clearing, ridge/mid/outer depth, no clipping | `3168bc6666a2357ee2dda2cc6e8ae2359299d5a18c61fffc1d7d20cc054ea0e3` |
| `m9_s1_fallback_menu_frame020.png` | fallback | 20 | Forced primitive fallback menu with new decor kinds rendered as safe flat blocks, no crash/garbage | `bc20fcdbc50b0559fd50e52d8f0a9e3c679bbbccc5db1fca57982410bf504fae` |
| `m9_s1_fallback_gameplay_frame060.png` | fallback | 60 | Forced primitive fallback gameplay: flat ridge/fern/pine blocks + campfire + HUD bar, playable/stable | `cb084b00008fdec3ff990eef358fde93910d19c3280a83704cb4a901803f3ce8` |

Frame-map note: standard capture timeline remains unchanged in Stage 1
(`ticks 0-29` menu, tick 30 confirms Survival, 31-599 gameplay, 600 pause,
660 resume, 3600+ game over); frame-dump indices match the previously verified
M8 standard mapping (menu 20, gameplay 60/300/450, low fuel 2400/2465).
Showcase windows use the presentation `anim_tick` clock: frames 560 and 675
fall inside the campfire (540–600) and forest (660–690 playing portion of
600–690) windows respectively. Fallback build uses the same scripted timeline.

## Stage 1 Determinism Check

Two independent cold-boot runs of `build-showcase/nightfire_wii_showcase.dol`
with fresh temporary Dolphin user directories produced **byte-identical frame
dumps for every complete overlapping frame 1–705 (0 mismatches)**; selected
sampled hashes (20, 60, 450, 560, 620, 675) matched exactly between runs.
Standard capture frames were produced from a separate cold-boot run; fallback
smoke frame 60/20 verified safe with no crashes or uninitialized reads.

## Stage 1 Acceptance Checklist (quickstart §5)

- [x] Gap review first, complete across six categories with Stage 1 statuses
      resolved and capture references; references aesthetic-only.
- [x] Layered composition: ridge + mid pine wall + outer ring + ferns/
      understory read as depth layers; cardinal lane windows open; ridge bases
      seated on ±44 visual ground; menu/gameplay/showcase framing varied and
      clip-free; M8 showcase hero/enemy/campfire windows retained.
- [x] Atmosphere/firelight: deeper cool blue-black night vs stronger warm
      orange/amber campfire; closer fog; richer bounded deterministic
      embers/smoke; campfire brightest anchor at normal and low fuel with
      coherent dimming and no white clip; two lights only; lantern subordinate
      and off on menu; no HUD wash.
- [x] Host tests (187/0) + boundary guards (3/3) green; all Wii targets build;
      Stage 1 captures hashed; repeated-frame determinism verified.
- [x] Provenance/credits Stage 1 notes added to `assets/visual/CREDITS.md` and
      `docs/art-direction.md`; M8 Stage 1 evidence untouched.

**Stage 1 accepted 2026-12-29.** Stage 2 (T016+) may begin.

---

# Stage 2 Evidence — Ember-Lit UI, Mode Indicator, Carried Bundle

Stage 2 was implemented only after Stage 1 acceptance above. It restyles the
textured UI path (mode select, HUD, pause, game-over) with the shared ember
skin, adds the read-only current-mode indicator, implements the M9 carried
bundle mapping (`visual_bundle_sticks`) and hero bundle geometry, extends the
isolated `build-m9` diagnostic timeline, and adds the isolated
`build-fallback` diagnostic target. Standard `NF_CAPTURE` timeline behavior
is unchanged; shipping build compiles out all capture/fallback code.

## Stage 2 Build and Host Validation

- `env -u DEVKITPPC -u DEVKITPRO make test`: **188 tests run, 0 failed,
  0 assertion failure(s)** (M9 bundle mapping tests included; deliberate M8
  expectation updates in `test_m8_reference_art.c` match `data-model.md` §11).
- `make check-boundary`: **PASS (3/3 guards)** (hardware headers in core,
  heap allocation, banned nondeterminism).
- Wii builds (all five, clean):
  - `build/nightfire_wii.dol` — sha256 `29495b95cfa91419f8988756967c5327722dce00ed73f0378f6c5c8b53c7cf16`
  - `build-capture/nightfire_wii_capture.dol` — sha256 `1b2551dcfd4c04bb1c1339b0af204154ac05ede50a5d367e02549a56cb20c0bc`
  - `build-showcase/nightfire_wii_showcase.dol` — sha256 `a919bf8578e4fe0979f915e3cf1c87021745d547ca8f5f482f7ccbb00e2e0f3d`
  - `build-m9/nightfire_wii_m9.dol` — sha256 `a80b5fec50d44f3db52ff50b85a6d5bfeba133bea6ad955541cb20a3407f9872`
  - `build-fallback/nightfire_wii_fallback.dol` — sha256 `8d9b5097b3c22bf666f3bbc92ff6f5eff42cdc6357a0094544a2d350fa15b7e4`
- Texture catalog untouched: `src/platform/platform_textures_data.h` remains
  20 entries / 67,648 bytes, sha256
  `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`.
- Runtime/build grep confirms no reference to `assets/inspirations/*.jpeg`
  in `src/`, `tools/`, `Makefile` or scripts; no third-party visual assets
  added.

## Stage 2 Diagnostic Capture Timeline (T024, verified in Dolphin)

`build-m9` (`-DNF_CAPTURE -DNF_CAPTURE_M9`) scripted timeline is pure
tick→input (real `sim_tick`/flow only, no EGM fabrication). Dolphin cold-boot
frame-dump indices matched sim ticks with +1..+2 frame offset (verified by
screen-state scan); fallback capture ran with the unchanged standard
`NF_CAPTURE` timeline.

| State | Sim tick | Frame(s) | Notes |
|-------|----------|----------|-------|
| Mode select Survival / Chill / Hardcore / Chill | 0 / 10 / 20 / 30 | 2–11 / 12–21 / 22–30 / 31–41 | Down, Down, Up |
| Chill PLAYING start | 40 | 42 | A confirm; bundle 0/3 hidden |
| Pickup 1 (log) | 90 | ~92 | carried 1/3 |
| Pickup 2 (branch) | 210 | ~212 | carried 2/3 |
| Pickup 3 (branch, carry limit) | 260 | ~262 | carried 3/3 |
| Stoke | 420 | ~422 | carried 2/3, fuel 99/100 |
| Chill PAUSED (Resume / Restart) | 450 | 451–510 (Resume), 511–520 (Restart) | Down at 510 |
| Chill restart PLAYING | 520 | 521+ | carried resets 0/3 hidden (frame 560) |
| Chill GAME OVER (Retry / Change Mode) | 4820 | 4821–4900 (Retry), 4901–4920 (Change Mode) | Down 4900, confirm 4920 |
| Mode select after Chill (Chill → Hardcore) | 4920 / 4940 / 4960 | 4921–4940 Chill, 4941–4960 Hardcore, 4961 PLAYING | Hardcore start |
| Hardcore PAUSED | 5050 | 5051–5110 | Resume selected; resume 5110 → PLAYING 5111 |
| Hardcore GAME OVER (Retry / Change Mode) | 7086 | 7088–7200 (Retry), 7201–7221 (Change Mode) | stable from 7088 |
| Mode select after Hardcore (Hardcore → Survival) | 7220 / 7240 / 7260 | 7222–7240 Hardcore, 7241–7260 Survival, 7261 PLAYING | Up wraps Hardcore→Survival |
| Survival PAUSED | 7350 | 7351–7411 | Resume selected; resume 7410 → PLAYING 7412 |
| Survival GAME OVER (Retry / Change Mode) | 10082 | 10082–10150 (Retry), 10151–10170 (Change Mode) | stable from 10082 |
| Mode select tail (Survival) | 10170 | 10171+ | confirm Change Mode returns menu Survival |

Presentation-only close-up camera windows (`platform_capture.h`, gated to the
first PLAYING session under `NF_CAPTURE_M9`) map to first-Chill telemetry
ticks `[30,50)`, `[81,101)`, `[191,211)`, `[251,271)` = sim ticks
`[70,90)`, `[121,141)`, `[231,251)`, `[291,311)` (bundle 0/1/2/3). Camera
smoothing returns to chase over several ticks afterward, so chase bundle
frames were chosen away from the windows.

Fallback capture note: the concurrent fallback cold boot dumped fewer frames
per sim tick (frame indices compressed; pause overlay observed in frames
548–587 and game-over overlay from frame 2592 onward), so fallback states were
located by rendered content rather than tick arithmetic. Fallback menu
(frame 20) and gameplay (frame 60) PNG hashes are **byte-identical** to the
Stage 1 fallback captures (`bc20fcdb…`, `cb084b00…`), confirming the primitive
path is unchanged.

## Stage 2 Capture Matrix (quickstart §6)

All paths under `specs/009-mood-ui-gameplay-polish/captures/`; 824×480 PNG
frame dumps.

| File | Build | Frame | Verifies | sha256 |
|------|-------|-------|----------|--------|
| `m9_s2_mode_select_survival_frame005.png` | m9 | 5 | Mode select ember panel/cards/hierarchy/hint, Survival card selected (accent bar/border) | `66ec765432fc4cea208c40cc40216ca7602a7e872be36d02687fb938ec0f6af9` |
| `m9_s2_mode_select_chill_frame015.png` | m9 | 15 | Chill card selected; all three cards/bests legible | `e398c100ee89c6a65d1f84de950b6da127ed3a4bb88130a02a02ac2003e9cc64` |
| `m9_s2_mode_select_hardcore_frame025.png` | m9 | 25 | Hardcore card selected; max-length description fits | `f75b75876e27f9f50fa7c933070bbff80fe207107e67d009823e4f0d8a97b425` |
| `m9_s2_hud_chill_frame425.png` | m9 | 425 | Chill HUD: `MODE: CHILL`, bordered fuel bar, timer/best, WOOD 2/3, compass; prompt/feedback slots clear | `d5d0554e4ccf9c6ddbc94d76dd3ab969227dc47ad1678cbb284b946c2966004e` |
| `m9_s2_hud_hardcore_frame5200.png` | m9 | 5200 | Hardcore HUD `MODE: HARDCORE` fits left of fuel bar; enemy-cleared scene | `56893ef3dd6a4f859181869cbbe9c1c635925afdc5ccfdd4f029c42c1c641976` |
| `m9_s2_hud_survival_frame7500.png` | m9 | 7500 | Survival HUD `MODE: SURVIVAL` after mode change | `0b8a70f127e494b4b6df33e521827e7c32762c5281f11bf076a6b337c2314ec1` |
| `m9_s2_pause_chill_frame455.png` | m9 | 455 | Pause ember panel: PAUSED, `MODE: CHILL`, 4 rows Resume selected, hint | `3ce273452e337cef978cd424777dfa14dfae54709999311278bb1fcd3f2b2e0d` |
| `m9_s2_pause_hardcore_frame5070.png` | m9 | 5070 | Pause `MODE: HARDCORE` fits centered | `d8fef8a2618097027ac6c400d70eda290e649b75a7df885ced4e0d1c64fb2f7b` |
| `m9_s2_pause_survival_frame7370.png` | m9 | 7370 | Pause `MODE: SURVIVAL` after mode change | `f89aeb45926d284a0cfc7c6249d4b89f20ea2c33d16c700e4706d323b9ca98fd` |
| `m9_s2_gameover_chill_frame4835.png` | m9 | 4835 | Game-over Chill: ember panel, TIME/MODE/BEST rows, NEW RECORD!, Retry selected, hint | `285dd77b45de507e513eea21ebebd0e19649e9d7d6f59cdd0ce458ecdc6ac58a` |
| `m9_s2_gameover_hardcore_frame7100.png` | m9 | 7100 | Game-over Hardcore MODE row value | `3a0cadf8500ee459e38a4dd78ec3310e46f3acf622a277adfddf55b0df391d52` |
| `m9_s2_gameover_survival_frame10120.png` | m9 | 10120 | Game-over Survival MODE row after mode change | `c0b79b6002ce86d4e0e44c0ae9d619f55151d53157c541ead85d215ff0112b59` |
| `m9_s2_bundle0_chase_frame060.png` | m9 | 60 | Bundle 0/3 fully hidden, WOOD 0/3 | `78aeb2a63f2b126d7b2a35e793f076702feb034b3491582dbc9667c81ff8b2de` |
| `m9_s2_bundle0_closeup_frame085.png` | m9 | 85 | Close-up 0/3: no bundle geometry | `db1455cad39be9ac11de6e17dd07a2a42012bafe26afde8f215eea5bdef3083d` |
| `m9_s2_bundle1_chase_frame110.png` | m9 | 110 | Bundle 1/3 after real pickup; WOOD 1/3 | `9cab740686853242f32f5d49703d136fd219225016a056bb622f0e156621c4aa` |
| `m9_s2_bundle1_closeup_frame130.png` | m9 | 130 | Close-up 1/3 readable | `84fe7f5719f85375a8da74fb5b78b99bdd610ca680aaf4bee9f28ff1eb3e1778` |
| `m9_s2_bundle2_chase_frame220.png` | m9 | 220 | Bundle 2/3 after second pickup | `059a3b81147545a8bcd3a6e07c14e6903337e8d9b464446f89813bf1e7e06764` |
| `m9_s2_bundle2_closeup_frame245.png` | m9 | 245 | Close-up 2/3 growing cluster, pale cut ends | `1704a74bc36c7d2f530a9867b940734c415a52a70ce67871618c9513802c7a59` |
| `m9_s2_bundle3_chase_frame290.png` | m9 | 290 | Bundle 3/3 at carry limit, WOOD 3/3 | `f5bd5cbc002dad837bb78323593343f72a237fb8a1359b02a7bfde9a5010a7b9` |
| `m9_s2_bundle3_closeup_frame300.png` | m9 | 300 | Close-up 3/3 readable, per-kind tint + pale cut ends | `a24c6b16d487d51264931445c94719feee9c0c38e3e9dcd31e77f58c22074c12` |
| `m9_s2_bundle0_restart_chill_frame560.png` | m9 | 560 | After pause→Restart: Chill HUD, WOOD 0/3, bundle hidden immediately | `73552092e51052da216e04e69a93d54cd14301586764ee43337f3cb2a4798a3e` |
| `m9_s2_fallback_menu_frame020.png` | fallback | 20 | Primitive fallback menu unchanged (byte-identical to Stage 1 capture) | `bc20fcdbc50b0559fd50e52d8f0a9e3c679bbbccc5db1fca57982410bf504fae` |
| `m9_s2_fallback_gameplay_frame060.png` | fallback | 60 | Primitive fallback gameplay/HUD unchanged (byte-identical to Stage 1 capture) | `cb084b00008fdec3ff990eef358fde93910d19c3280a83704cb4a901803f3ce8` |
| `m9_s2_fallback_pause_frame560.png` | fallback | 560 | Primitive fallback pause overlay (M8 geometry, no textured helpers) | `16770f10adc90ad9dee3d02f074a79205af94c6693e44f50d36cfc6dceee769b` |
| `m9_s2_fallback_gameover_frame2880.png` | fallback | 2880 | Primitive fallback game-over overlay (M8 panel y=100/h=280, primitive rows) | `ce98dee6c250610fe5a6b35d5f3005dbd299f676dda3b5e2ae6fb1345e433ba1` |

## Quickstart §6 Validation Results

1. **Ember-lit UI all screens**: verified in captures above — shared panel
   fill/border/accent strip/corner ticks, accent left bars on selection, title
   scale 4 menu / scale 3 pause+game-over, label/value scale 2, muted scale 1
   descriptions/hints; all existing strings/labels/item counts preserved;
   hints present on menu/pause/game-over; longest strings fit at 4:3
   (`MODE: HARDCORE` ends x=182 < fuel bar x=200).
2. **Current-mode indicator**: `MODE: CHILL/HARDCORE/SURVIVAL` observed on
   HUD and pause, `MODE` row value on game-over, after selection, pause
   restart, and game-over Change Mode transitions; derived read-only from
   `game_mode_info(es->mode)->name`.
3. **Carried bundle**: default limit 3 shows exactly 0/1/2/3 sticks in chase
   and close-up frames; hidden at 0 (including immediately after restart at
   frame 560); updated after real pickups/stoke; count derived per frame from
   `visual_bundle_sticks()` + `gc->carried_count`/`carried_kinds[]` with no
   cached EGM field. Theft shrink is verified in Stage 3 once theft lands.
4. **HUD feedback hooks**: layout verified clear at all slots (mode text,
   bordered fuel bar, timer/best, WOOD caption/carried, compass, prompt
   y=392 and feedback y=366 reserved and empty). Feedback timers/strings
   (`+1 WOOD`/`STOKED`/`STOLEN!`) are implemented in Stage 3 (T030/T036/T038);
   Stage 2 verifies pickup/stoke state changes immediately through
   `gc->carried_count`/fuel and HUD readouts (frames 110/220/290/425).
5. **Fallback unchanged**: fallback menu/gameplay hashes byte-identical to
   Stage 1 (`bc20fcdb…`, `cb084b00…`); fallback pause/game-over show the
   unchanged M8 primitive geometry (game-over panel kept at y=100,h=280);
   fallback code calls only `draw_rect_2d`/`draw_fallback_frame`, never the
   new textured `platform_ui_solid_rect`/`platform_ui_ember_panel` helpers.
6. **Tests/builds/determinism**: 188/0 host tests, 3/3 guards, all five Wii
   builds green; captures hashed above. **Determinism:** two cold-boot runs
   of `build-m9/nightfire_wii_m9.dol` (10,260-frame run vs 4,969-frame
   repeat, separate fresh Dolphin user dirs) produced byte-identical PNGs for
   all overlapping frames 1..4,968 (0 mismatches; final truncated frame 4,969
   excluded from comparison). The verified 1..4,920 range covers the full
   Stage 2 capture map including the Chill game-over window (frames
   4,821–4,920).

**Real-Wii status: PENDING** — no physical Wii/Nunchuk hardware available;
all verification above is host tests, cross-builds, and Dolphin 2609b.

**Stage 2 accepted 2026-12-30.** Stage 3 (T026+) may begin.

---

# Stage 3 — Balance, Theft, Interaction Clarity, Feedback (T026–T042)

## Stage 3 Implementation Status (T026–T039)

Stage 3 began only after the Stage 2 acceptance above. Tests were written
first (T026/T028/T029/T035) and observed failing; after T027–T038 the full
suite passed `199 test(s) run, 0 failed, 0 assertion failure(s)` and
`check-boundary: PASS (3/3 guards)`. Only the deliberate pin updates listed
in `data-model.md` §11 were made to existing suites
(`test_egm_state.c`, `test_m4_shadows_audio.c`,
`test_m6_game_modes_flow.c`, `test_fuel_decay.c`); the new
`tests/test_m9_polish.c` covers balance/pacing, enemy catch, feedback
layout/freeze/restart, theft rules/cooldown/ordering, wood target rules and
flash hooks.

- **T027 balance/shape:** `BalanceConfig` 212 → **220** bytes with appended
  `theft_protection_ticks = 120u` (2.0 s) and `feedback_flash_ticks = 30u`
  (0.5 s), inherited by all modes; defaults/presets retuned per
  `data-model.md` §2.2 (Survival 0.85/s + 0.035 drift, 4 enemies, approach
  0.20–2.20; Chill 0.40/s + 0.020, 0 enemies; Hardcore 1.60/s + 0.090,
  10 enemies, 0.35–2.80). All other tunables unchanged.
- **T030 feedback state:** `FeedbackState` 24 B at `GoldfishContext` offset
  5988 (total 6016); init via memset with `last_theft_enemy` sentinel
  `0xFFFFFFFFu`; `AUDIO_CUE_THEFT = 4`, `AUDIO_CUE_COUNT = 5`.
- **T031 enemy catch:** `EnemyTickResult` 16 B with inclusive 1.5-reach
  catch detection independent of fuel/contact, lowest alive slot,
  destroyed/light-destroyed slots excluded, no-catch sentinel.
- **T032/T033 theft module + wiring:** `src/core/theft.c` exact rule table
  (requires player catch + live session + cooldown 0 + carried > 0; steals
  exactly one LIFO stick; sets cooldown 120, flash 30, `last_theft_enemy`,
  emits `AUDIO_CUE_THEFT` at 1.0 intensity; zero carried is a no-op);
  `sim.c` step 3g ticks theft timers before `enemy_update`, latches contact,
  then calls `theft_step` (harass drain only while the session lives).
- **T034 audio:** `assets/audio/theft.wav` derived solely from CC0
  `enemy_hiss.wav` (0.16–0.44 s excerpt, 1.27× pitch-up, 0.218406 s, 4 ms
  attack + exponential decay, peak-normalized to −3.0 dBFS, +8.9 dB over the
  excerpt; 32 kHz/16-bit/mono); `tools/wav2c.c` `SOUNDS[]` entry
  `theft.wav` → `g_pcm_theft`/`NF_PCM_THEFT_SAMPLES 6989`; 7th voice in
  `platform_audio.c`; provenance in `assets/audio/CREDITS.md`.
- **T035/T036 interaction target:** pure `wood_interact_target` in
  `src/core/wood_gathering.c` (STOKE precedence, inclusive pickup 2.5 /
  stoke 3.0 ranges, nearest-then-lower-index tie, `CARRY FULL` prompt with
  prop index and NONE action at cap, exact prompt strings); pickup/stoke
  flash hooks set only on successful actions (including clamped stokes).
- **T037 pickable cues:** active props render a brighter wood tint with
  pale cut ends on `PLATFORM_TEX_WHITE` using `VISUAL_ROLE_PICKUP_CUE`;
  one warm pulsing glint per active prop (`PROP_GLINT_SALT`) plus at most
  one pulsing 12-segment target ring at the selected prop (or the campfire
  for STOKE) using the read-only `wood_interact_target` result;
  `decor_fallen_log` cut ends changed to dark `BARK` so decor never shows
  the pickable cue.
- **T038 HUD prompt/feedback:** prompt centered at `(320, 392)` scale 2 and
  feedback centered at `(320, 366)` scale 2 in `draw_ui_hud`, priority
  `STOLEN!` (accent) > `STOKED` (accent) > `+1 WOOD` (cream) while the
  respective timer is nonzero; carried text flashes accent on pickup;
  fallback HUD untouched.
- **T039 timeline:** `capture_m9_input` in `src/platform/platform_capture.c`
  extended with the Stage 3 tail (constants recorded in the file and below),
  plus the Stage 3 theft close-up window `M9_S3_CLOSEUP_THEFT_PLAY_START/END
  520u/540u` (telemetry ticks of the fourth PLAYING session = sim ticks
  10740..10759), gated in `m9_camera_override` to `s_m9_play_sessions == 4u`.
  The standard `NF_CAPTURE` timeline stays byte-compatible (confirm 30,
  pause 600/resume 660, game over at 3390 under the new balance — verified
  by host probe); shipping defines no capture macros.
- **`ElephantState` size correction:** the actual size is **1276** bytes,
  not 1268 as originally pinned: `ElephantState` embeds the 220-byte
  `BalanceConfig` (the earlier note underestimated 212 → 1268 by assuming
  212 + 1056 + padding). The save codec, version and serialized layout are
  unchanged (only `best_times` is serialized); the layout pin in
  `test_m9_polish.c` asserts 1276 with the rationale comment, and the
  quickstart §2.1/§8 checklists were corrected. Recorded here as an
  arithmetic correction, not a layout change.

## Final Stage 3 Build Hashes

| Target | File | sha256 |
|--------|------|--------|
| shipping | `build/nightfire_wii.dol` | `caec1262714934ecf927fdebee5b041f9021f2361cb195c626b072c46d09ac0f` |
| standard capture | `build-capture/nightfire_wii_capture.dol` | `6d600bdf7456968c9067dcebaa1e8fd6bea76dac68559cf107bdcd25ce28b7f8` |
| showcase | `build-showcase/nightfire_wii_showcase.dol` | `819dbd28fe5403b0c65cadcc79716a7b710698e766498dd3c713eef69beaf616` |
| M9 evidence | `build-m9/nightfire_wii_m9.dol` | `267444246f7a268be3b9d3a6025c1a313d7f6a8ad57ca4dbb0ef90425b3b25e5` |
| forced fallback | `build-fallback/nightfire_wii_fallback.dol` | `4eefda74b3f97a0f694914954be9c8ea3e8d26e096f610681c39eedf976f40b1` |
| perf diagnostic (temporary, not shipped) | `build-perf/nightfire_wii_perf.dol` | `06b3c67d3a8787a147a192a69c2dab60c514ccd048b1217f0ab0b1a4709cb8e4` |

All five Wii targets build green after the final source restore
(`make all capture capture-showcase capture-m9 capture-fallback`), with the
shipping and M9 hashes identical before/after the temporary perf patch,
confirming byte-identical restoration.

## Balance / Mode Pacing Diff (FR-087 / SC-050)

Before/after table per `data-model.md` §2.2:

| Tunable | M8 Survival | M9 Survival | M8 Chill | M9 Chill | M8 Hardcore | M9 Hardcore |
|---------|-------------:|-------------:|----------:|---------:|------------:|------------:|
| `base_drain_per_sec` | 1.0 | **0.85** | 0.5 | **0.40** | 1.5 | **1.60** |
| `difficulty_factor` | 0.05 | **0.035** | 0.025 | **0.020** | 0.075 | **0.090** |
| `enemy_count` | 3 | **4** | 0 | **0** | 8 | **10** |
| `enemy_approach_rate_min` | 0.15 | **0.20** | 0.15 | **0.20** (inherited) | 0.25 | **0.35** |
| `enemy_approach_rate_max` | 2.0 | **2.20** | 2.0 | **2.20** (inherited) | 2.5 | **2.80** |
| `theft_protection_ticks` | — | **120u** | — | 120u (inherited) | — | 120u (inherited) |
| `feedback_flash_ticks` | — | **30u** | — | 30u (inherited) | — | 30u (inherited) |

Derived verification (seed `0x4E465749u`, host probe over the real core):

- **60-tick idle fuel:** Survival **99.132797**, Chill **99.590172**,
  Hardcore **98.355751** (pins in `test_m9_polish.c`).
- **Analytic drain to empty:** ~55.1 s / 82.0 s / 32.6 s (Chill longest,
  Hardcore shortest — ordering pinned).
- **No-input game-over ticks (host sim, live enemies):** Survival **3237**
  (53.95 s), Chill **4920** (82.0 s), Hardcore **1885** (31.4 s) — matches
  the analytic ordering.
- **Scripted host pacing probe** (identical input per mode: fuel start 50,
  8 props in range, stoke attempt every 600 ticks for 1800 ticks): final
  fuel Survival **53.758842**, Chill **74.005051**, Hardcore **0.256059**,
  with 3 successful stokes per mode (87 stoke-flash ticks) — clearly
  distinct mode pacing under identical input while all other mechanics
  (enemies, theft, prompts) stay live.
- **Real-timeline session lengths (Dolphin-verified game-over frames):**
  Chill session 2 spans sim ticks 520→5501 (83.0 s), Hardcore 7260→9225
  (32.8 s), Survival 10220→13559 (55.7 s), Chill tail 13740→18660 (82.0 s)
  — the analytic ordering holds in the shipped flow.

## Stage 3 Capture Matrix (quickstart §4/§7)

All files under `specs/009-mood-ui-gameplay-polish/captures/`; 824×480 PNG
frame dumps from the final `build-m9` (m9), `build-showcase` (showcase) and
`build-fallback` (fallback) cold-boot runs.

**Frame anchoring method:** Dolphin's frame-dump numbering shifts by one at
some screen transitions (deterministically in both cold-boot runs), so every
capture frame below was located by rendered content rather than tick
arithmetic: full-screen overlay diffs for pause/game-over entry, pixel
analysis of the reserved HUD bands (feedback y≈366, prompt y≈392) for
pickup/stoke/theft text, frozen-window membership for pause/game-over, and
the close-up camera switch for the theft window. The host tick simulator
(`platform_capture.c` + real core, seed `0x4E465749u`) provides the state
map; the key theft ticks are 10745 / 10946 / 11142 (carried 3→2→1→0,
cooldown 120 set each time, feedback flash 30).

| File | Build | Frame | Verifies | sha256 |
|------|-------|-------|----------|--------|
| `m9_s3_mode_select_survival_frame005.png` | m9 | 5 | Mode select, Survival card highlighted (final build) | `d3c0b9b313600a09d0224a30dc3ec2947b8f651f145b54c5217303f82d44a32e` |
| `m9_s3_mode_select_chill_frame015.png` | m9 | 15 | Chill card highlighted after Down | `228c0169691e63f30de10399ff1fd771e0fdbfe7dabe7df144379b3407ebfa6d` |
| `m9_s3_mode_select_hardcore_frame025.png` | m9 | 25 | Hardcore card highlighted; max-length description fits | `c78d973862bf5a57cee80cc2fffdc31997498ad9a0d54ff60787a8311a374a4a` |
| `m9_s3_stoked_chill_frame421.png` | m9 | 421 | `STOKED` feedback (accent), fuel restored to full bar, `A: STOKE` prompt, carried 3→2 | `9cb996df5ed64b28b7f4a666e4b92f8beeefebd93e41b37ab65224353bad021c` |
| `m9_s3_pause_chill_frame455.png` | m9 | 455 | Chill pause inside frozen window 451–511 (`MODE: CHILL`, 4 rows) | `7ba29a7c935770fc33ac2ddee324f2caa9db1675a0f1183c9b02e9e7dd3aba8e` |
| `m9_s3_pause_hardcore_frame7370.png` | m9 | 7370 | Hardcore pause inside frozen window 7352–7410 | `7413453650b9f7a1bbc60d2ecd58ad8b558f8677aec250a284aba10dacece95f` |
| `m9_s3_hud_hardcore_frame7500.png` | m9 | 7500 | Hardcore HUD `MODE: HARDCORE`, 10-enemy scene | `6a2ee12078346ac4e444d29896cf8676f0010d950c873b970ac1b167d937e72f` |
| `m9_s3_gameover_hardcore_frame9230.png` | m9 | 9230 | Hardcore game-over inside frozen window 9227–10150 | `de412fec90675ae437212601d66c9393b568518b56ded95b839d1b5fb832226f` |
| `m9_s3_target_pickup_prompt_frame10250.png` | m9 | 10250 | `A: PICK UP` prompt + 12-segment target ring + prop glint on prop 27; pale cut ends vs dark decor | `d0706b573cc978d0fbb543dd27434fbcc70b40037cff01c54683e6c9a1ce4d46` |
| `m9_s3_feedback_plus1wood_1of3_frame10261.png` | m9 | 10261 | `+1 WOOD` feedback same frame as pickup; prompt switches to `A: STOKE`; carried 1/3 | `7ac0659b343285cfc5320b980636729147fa80d1d12f4b3d1625f6b771ba9d0c` |
| `m9_s3_pickable_vs_decor_frame10315.png` | m9 | 10315 | `A: PICK UP` on cluster prop 1; pickable glints/cut ends distinct from dark decor logs | `0bf4801c89367f9026f7f861dc76aac573a1aa54b51fc4162334d5d2324b163d` |
| `m9_s3_feedback_plus1wood_2of3_frame10332.png` | m9 | 10332 | Second pickup: `+1 WOOD`, carried 2/3, target ring moves to prop 10 | `aaa8f5d91de57be9116c85b7feba3dc180681db984d00c358c1540b66429b40e` |
| `m9_s3_carry_limit_3of3_frame10361.png` | m9 | 10361 | Carry limit 3/3: prompt hidden (no prop in range), `+1 WOOD` flash | `0f36634a7a6cf49112addac9ece29de6a983d05a80c8ee2bb599fe9a33145eae` |
| `m9_s3_hud_survival_3of3_frame10400.png` | m9 | 10400 | Clean Survival HUD: `MODE: SURVIVAL`, 3/3 bundle visible, prompt/feedback slots clear | `a26a803ac83ef2c0f4a7a5086cf1a8f058cc155bc588e35a01d97731aa8afee7` |
| `m9_s3_carry_full_frame10530.png` | m9 | 10530 | `CARRY FULL` accent prompt at respawned prop 1 while 3/3 | `4d801cdc7ac7299737fe436368bdbdab20514a886d4566e1cd1e8fba69c0c608` |
| `m9_s3_theft_closeup_before_3of3_frame10746.png` | m9 | 10746 | Theft close-up camera (telemetry window [520,540)), pre-theft 3/3 bundle | `92809e1add637057c58f163ff126ea4539b96d790b9e3fefee2d82341a251405` |
| `m9_s3_theft_closeup_stolen_2of3_frame10747.png` | m9 | 10747 | First theft: `STOLEN!` accent feedback, bundle shrinks 3→2 in close-up | `51d1483bd3c433d98bcd10f8602f655e927ef6ef339a71dab5582107880bd5bd` |
| `m9_s3_chase_after_theft_2of3_frame10770.png` | m9 | 10770 | Chase camera after theft, 2/3 bundle, `STOLEN!` still visible (flash spans frames 10747–10776) | `db39aa1d6fcaa9bd8a9b84e1ef5a82588513aa622cade7993e4bc627aaba6c25` |
| `m9_s3_cooldown_hold_2of3_frame10790.png` | m9 | 10790 | Cooldown hold: enemy stays in catch range, no repeat theft (cd ≈ 81), flash expired | `32324789ab695a5128aae7b5d0669c25e1e3fbecb09ad06fde6c8e1a6b8f6eb6` |
| `m9_s3_pause_survival_cd66_frame10820.png` | m9 | 10820 | Survival pause inside frozen window 10802–10880: scene/UI/cooldown frozen at cd=66 | `746f307e301f32421294a28f465d7c2b854a02e5b7ebefb9cf35d085cb8a3333` |
| `m9_s3_theft_second_1of3_frame10947.png` | m9 | 10947 | Second theft after cooldown: 2→1, `STOLEN!`, cooldown reset | `7f13adc9d5ce0ba1672f9d1bf9e59b985b05ea5d4f412486a75b874510fac4f3` |
| `m9_s3_theft_third_0of3_frame11143.png` | m9 | 11143 | Third theft: 1→0, `STOLEN!`; bundle hidden from here on | `59dc99e185586b350eec2485438100f0ec05461de4e26f80d4546e156ecfd4e3` |
| `m9_s3_bundle_hidden_after_theft_frame11200.png` | m9 | 11200 | 0/3: bundle fully hidden, no feedback, enemies still active | `8d061e774b770709d879b4ec4f563ef812871dcc2a950814e867d4c6e3c9966b` |
| `m9_s3_gameover_survival_frame13570.png` | m9 | 13570 | Survival game-over inside frozen window 13559–13679 (TIME/MODE/BEST rows) | `45eb831b2502a34decffca01277f090867214dee20a3a7a99cf5356532537057` |
| `m9_s3_chill_near_normal_fuel_frame13780.png` | m9 | 13780 | Chill near fire, fuel 99.7: campfire brightest anchor (max luminance 254 at fire) | `2d507de7056312d992fc525735d0016b0c94f753947363d9bc9f12b617478f20` |
| `m9_s3_chill_far_normal_fuel_frame13980.png` | m9 | 13980 | Chill far from fire (16.9,1.5), fuel 98.2: deep dark forest mood, HUD readable | `28044d6dca6d65cbbfd8b2420ea9b1463c3e4da2dc81a64741fe0642b2a23612` |
| `m9_s3_chill_far_low_fuel_frame18160.png` | m9 | 18160 | Chill far, fuel 16.1: coherent dimming, mean luminance 10.7→5.9 vs normal | `74fa92f2eb7e49245f58833d311704a0ea050d0eb9c37ab5cfbf04654562cada` |
| `m9_s3_chill_near_low_fuel_frame18360.png` | m9 | 18360 | Chill near, fuel 9.9: fire still brightest anchor (max 248 at fire), fuel-bar fill 307→33 px | `9ba6b28b8f836d41b98959d1d0e096793cafc7d2603731e3063f18fc92fd9e2f` |
| `m9_s3_gameover_chill_frame18670.png` | m9 | 18670 | Chill game-over inside frozen window 18660–18844 (end of run) | `0b1ba8b1c5733ffbae71d6ff31ae0c2119854f065141478fc2234bf44e0d0f54` |
| `m9_s3_showcase_hero_frame180.png` | showcase | 180 | M8 hero window retained (150–210) with M9 layered forest behind | `ae437600d81ae4c8dfe2820b129579b4ecc62cf2a69246e63ba8e9e9cf136ee5` |
| `m9_s3_showcase_enemy_frame430.png` | showcase | 430 | M8 enemy window retained (420–450), ember eyes in layered depth | `c6709cff8e8fb9589ff79e821e0e1f65111f14564a36ac440e6e4272e8b4333f` |
| `m9_s3_showcase_campfire_frame560.png` | showcase | 560 | M8 campfire window retained (540–600): stone ring, layered flame, 32 embers, 12 smoke | `3dcb5534fe6ea13ae490e62a880c90b3d7362202fe0b973052a4da7f8fc23763` |
| `m9_s3_showcase_forest_frame675.png` | showcase | 675 | Post-600 wider forest/campfire establishing window (Stage 1 addition) | `c36976ff3c27c10404f526e6b49456ad1d06d5160e8f2ac57db495ec2ad226c7` |
| `m9_s3_fallback_menu_frame020.png` | fallback | 20 | Primitive fallback menu — byte-identical to Stage 1/2 captures (`bc20fcdb…`) | `bc20fcdbc50b0559fd50e52d8f0a9e3c679bbbccc5db1fca57982410bf504fae` |
| `m9_s3_fallback_gameplay_frame060.png` | fallback | 60 | Primitive fallback gameplay/HUD — byte-identical to Stage 1/2 (`cb084b00…`) | `7a7e8f2ce3dcd42f206479d53e41a9e613519cfdff5706100a3d55c75af659f5` |
| `m9_s3_fallback_pause_frame560.png` | fallback | 560 | Primitive fallback pause (dim + panel geometry, no textured helpers) | `b9b4db37146f65962cc0ae37b50946943960c7b372b9be2e995fef6f1728e60b` |
| `m9_s3_fallback_gameover_frame3100.png` | fallback | 3100 | Primitive fallback game-over (M8 panel y=100/h=280) | `4d4a3049ec6de4d0fec74d34f700ee58ce0fa766127e866ac6c3b56085dbb23e` |

## Determinism and Freeze (T041 / quickstart §7)

- **Two cold-boot runs** of the final `build-m9/nightfire_wii_m9.dol`
  (fresh Dolphin `-u` dirs, `DumpFrames` + `DumpFramesSilent`,
  `EmulationSpeed=0.0`): run A dumped **18,845** frames, run B **18,848**.
  All **18,844** complete overlapping frames (1..18,844) are
  **byte-identical (0 mismatches)**. Run A's final file 18,845 was
  truncated at process stop (24,576 bytes vs 41,991 complete in B) and is
  excluded per the M7/M8 protocol. Both runs exceed the 18,780-frame
  target and cover the entire Stage 3 timeline through the Chill-tail
  game over (sim tick 18,660) plus its frozen window — menu, all-mode
  gameplay, UI, bundle, prompts/feedback, thefts, pause, game-over.
- **Frozen windows (identical consecutive PNGs):** Chill pause
  451–511 (61 frames) and 5051–5110 (60); Chill game-over 5503–7201
  (1,699) plus 7202–7220 after the selection Down; Hardcore pause
  7352–7410 (59); Hardcore game-over 9227–10150 (924) plus 10151–10170
  after the selection Down; Survival pause 10802–10880 (79); Survival
  game-over 13559–13679 (121) plus 13680–13699; Chill-tail game-over
  18660–18844 (185, end of run). Scene, camera, smoke, embers, bundle,
  prompts, feedback and panel content are all frozen in these windows.
- **Cooldown/timer freeze:** the host tick probe shows the first theft at
  tick 10745 setting cooldown 120; the pause input at 10800 freezes the
  cooldown at **66 across the whole pause (ticks 10800–10879)** with fuel
  and all feedback timers held, and the second theft lands at 10946 only
  after the cooldown window has long expired (boundary rule pinned by
  host tests). The third theft at 11142 is distance-driven (enemy closes
  to ≤1.5), not cooldown expiry.
- **Feedback spans:** `STOLEN!` is visible in frames 10747–10776 /
  10947–10976 / 11143–11172 — exactly the 30-tick flash pinned in
  tests (each span start/end confirmed by prompt/feedback band pixel
  analysis); `+1 WOOD` and `STOKED` spans verified the same way
  (frames 421–449 for STOKED, 10261–10289 for the first pickup).
- **Restart reset:** Stage 2 already verified carried 3→0 and bundle hidden
  immediately after pause→Restart (frame 560 map); the Stage 3 theft state
  also resets on restart/mode change (host tests pin the reset).

## Maximum-Entity Performance (T041 / quickstart §7)

- **Temporary diagnostic build** `build-perf/nightfire_wii_perf.dol`
  (not shipped), sha256
  `06b3c67d3a8787a147a192a69c2dab60c514ccd048b1217f0ab0b1a4709cb8e4`,
  built with `-DNF_CAPTURE -DNF_CAPTURE_M9` from temporarily patched
  sources (M8 precedent, all restored byte-identically after — verified by
  `cmp` against backups, and shipping/M9 dol hashes unchanged):
  - `game_mode.c` Hardcore preset `base_drain_per_sec = 0.0f`,
    `difficulty_factor = 0.0f` (fire never dies; session never ends),
  - `elephant_state.c` `spark_burst_count = 128u` plus a forced
    `spark_emit_burst` every sim tick (all 128 spark slots active every
    tick),
  - `platform_capture.c`: stay on Hardcore in the menu (M9_UP_CHILL
    disabled), pause inputs disabled, continuous circular chase walk after
    tick 600 (same path as the standard capture timeline).
  The session is therefore real **Hardcore maximum entities**: 10 enemies
  harassing the lit campfire, 32 props, 180 decor incl. ridge/fern, 12
  smoke, 32 embers, 128 sparks, both glow layers, full HUD/prompt/feedback
  rendering each frame.
- **Environment:** Dolphin 2609b (Qt), JITARM64 SC, Metal backend, HLE
  audio, throttled real-time (no EmulationSpeed override); fresh user dir
  with `Config/GFX.ini [Settings] ShowFPS/ShowVPS/ShowSpeed/
  ShowSpeedColors = True`; window captures 1280×1016 (2× of the 640×508
  window).
- **Samples:** four OSD screenshots taken 20 s apart (>60 s continuous
  sampling window during the sustained max-entity walk):

| Sample | Speed | Max | FPS (host) | VPS | Screenshot (sha256) |
|--------|-------|-----|------------|-----|---------------------|
| 1 | **100%** | 337% | 51.05 | **59.94** | `m9_s3_perf_osd_maxentities_s1.png` (`91ed8186bd3de2016be471fa04b31762bb154fdea4732d5efeca7fb12b694283`) |
| 2 | **100%** | 349% | 47.34 | **59.94** | `m9_s3_perf_osd_maxentities_s2.png` (`84187580de53cd52b7e9d1c5bbf77f1844103c4f5c209ce1d40ecc3adb6607e6`) |
| 3 | **100%** | 339% | 47.98 | **59.94** | `m9_s3_perf_osd_maxentities_s3.png` (`40e836e8aca61a1f286a3ca467b300152b4dff00613d2fa1ecd983098b11e8bc`) |
| 4 | **100%** | 332% | 46.55 | **59.94** | `m9_s3_perf_osd_maxentities_s4.png` (`c78209471d844a4921a2e2b0dcb2ea0aec9fa4cb1b3ffced8b585f62ba6a90bb`) |

  OSD values were read from the screenshots by OCR (macOS Vision). The OSD
  also shows `MODE: HARDCORE`, a live `A: STOKE` prompt and `WOOD 1/3`
  carried readout, confirming active gameplay (including an enemy theft)
  under load. Capture builds run exactly one sim tick per frame by
  construction (`main.c` NF_CAPTURE path), so VPS 59.94 = ~59.94 sim
  updates/sec sustained.
- **Result: Speed 100% and VPS 59.94 sustained across the >60-second
  maximum-entity session with no sustained drops or stalls**; host FPS
  46.55–51.05 is the same host-compositor behavior documented in M7/M8
  (VPS/Speed show the emulated 60 Hz pacing holds). **No presentation
  degradation was applied** (decor stayed 180 incl. ridge 24 and ferns,
  smoke 12, embers 32, spark ring 128, both glow layers; no
  enemies/pickups/HUD dropped). Real-Wii performance remains pending
  hardware sign-off.

## Fallback Verification (T041 / quickstart §7)

- Forced-fallback diagnostic (`-DNF_CAPTURE -DNF_FORCE_FALLBACK`), cold
  boot, 4,255 dumped frames, no crash or garbage through menu → gameplay →
  pause → game over.
- **Primitive path unchanged:** fallback menu (frame 20) and gameplay
  (frame 60) PNGs are **byte-identical** to the accepted Stage 1/Stage 2
  captures (`bc20fcdb…`, `cb084b00…`).
- **Content-located states** (the forced-fallback run's dump numbering runs
  ahead of the scripted tick map — the same documented behavior as M8 and
  Stage 2, so states are located by rendered content, not tick
  arithmetic): the pause overlay window is frames 548–587 (40 identical
  frames; full-screen dim measured: mean luminance 10.37 → 7.42, pause
  panel region 59,294 panel-coloured pixels vs 29,480 in the preceding
  gameplay frame) and the game-over window is frames 3061–4254 (1,194
  identical frames; panel region 78,696 pixels vs 1,903 before entry).
- **Playability:** the primitive fuel bar drains across the run (fill
  measured 233 → 202 → 82 → 2 → 0 pixels of the 240-px track), the walk
  progresses every frame, and the run reaches game over and freezes
  normally.
- **Static audit:** the fallback path calls only
  `begin_2d_fallback()` → `draw_fallback_overlay()` →
  `draw_rect_2d`/`draw_fallback_frame` (plus the flat scene); no M7–M9
  textured helper (`platform_ui_solid_rect`, `platform_ui_ember_panel`,
  `platform_models_*`) is reachable when `textures_ok`/`ui_ok` are false,
  and the fallback pause/game-over geometry stays at the accepted M8
  shape (game-over panel y=100, h=280).

## Provenance, Credits and Asset Audit (T043/T044)

- `make textures` run twice: byte-identical, unchanged 20-entry /
  67,648-byte catalog, `platform_textures_data.h` sha256
  `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`
  (same as the M8 baseline — no new tiles).
- `make pcm` run twice: byte-identical 7-voice header
  `platform_audio_pcm.h` sha256
  `ed2b158fc53da81b5e6ef355e09473cd747ad27fa40af0fbe0aee597f2902`
  (existing 6 voices unchanged; `g_pcm_theft` is the only addition).
- `assets/audio/CREDITS.md` records the `theft.wav` derivation
  (CC0 `enemy_hiss.wav` excerpt, edit chain, license); no other audio
  changed.
- `assets/visual/CREDITS.md` and `docs/art-direction.md` carry the Stage 3
  provenance/implementation notes (pickable cue, target ring, glint,
  feedback/prompt language, theft bundle shrink).
- Inspiration audit: `grep -rn "inspiration" src tools Makefile` → no
  matches; no `.jpeg`/`.jpg` reference anywhere in `src/`, `tools/` or the
  build; `assets/inspirations/*.jpeg` are never loaded, shipped or copied.
  No third-party assets were added (visual credits: third-party = none).

## Whole-Feature Validation (T045 / quickstart §8)

- `env -u DEVKITPPC -u DEVKITPRO make test` → **199 test(s) run, 0 failed,
  0 assertion failure(s)** (M1–M8 suites pass with only the documented
  deliberate pins; new M9 suite passes).
- `make check-boundary` → **PASS (3/3 guards)**.
- `make all capture capture-showcase capture-m9 capture-fallback` → all
  five targets build green (hashes above); the shipping build defines no
  capture/fallback macros (`platform_capture.c` compiles to an empty
  translation unit without `NF_CAPTURE`; the `all` target adds no
  `EXTRA_CFLAGS`).
- EGM/save pins hold: `BalanceConfig 220`, `GoldfishContext 6016`,
  `FeedbackState 24`, `EnemyTickResult 16`, `ElephantState **1276**
  (corrected from the stale 1268 note — see above), palette 36/144, decor
  192/180/9; save codec/version/layout unchanged.
- M8 Stage 1 evidence under `specs/008-reference-art-upgrade/` remains
  untouched (before captures reused unmodified; only read for comparison).
- Gap review: **UI-4 resolved** (see `gap-review.md`); ED-3 remains the
  only deliberate deferral. All other statuses unchanged from Stage 1/2.

**Real-Wii status: PENDING** — no physical Wii/Nunchuk hardware available;
all Stage 3 verification is host tests, cross-builds, and Dolphin 2609b on
Apple silicon. Real-hardware sign-off must not be inferred from emulation.

**Stage 3 accepted 2026-12-30.** All user stories (US1–US4) are
implemented and validated; Polish tasks T043–T045 completed with the notes
above.
