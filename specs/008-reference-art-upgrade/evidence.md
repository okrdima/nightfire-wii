# M8 Evidence — Reference Art Upgrade

- **Date:** 2026-12-26
- **Host:** macOS 27.3.1 (26C91), arm64; Apple clang 21.0.0 (clang-2100.5.3.3)
- **devkitPPC:** 16.2.0 (`powerpc-eabi-gcc`), `/opt/devkitpro`
- **Dolphin:** Dolphin 2609b, Qt, Metal backend, JITARM64 SC, HLE audio;
  frame-dump PNGs at 824×480 via CLI with fresh temporary user directories
  (`-u`, `-b -e`, `-C Dolphin.Movie.DumpFrames=True`,
  `-C Dolphin.Movie.DumpFramesSilent=True`, `-C Dolphin.Core.EmulationSpeed=0.0`)

## Stage Order Record

Stage 1 (US1 hero + US2 rock-golem enemies, T001–T021) was validated and
accepted **before** Stage 2 (US3 campfire/environment + US4 lighting/atmosphere,
T022–T035) implementation and capture work. The Stage 1 evidence below was
recorded while the working tree still contained only Stage 1 implementation
changes; the premature Stage 2 decor test edits were removed for the Stage 1
test/build/sign-off run and restored only afterward as the T022 test-first step.

---

# Stage 1 Acceptance — Hero and Rock-Golem Enemies

**Status: ACCEPTED** (2026-12-26)

## Stage 1 Checksums and Builds

- **Host tests:** `179 test(s) run, 0 failed, 0 assertion failure(s)`
  (`env -u DEVKITPPC -u DEVKITPRO make test`; includes updated M7 palette pins
  and new M8 palette + `visual_bundle_sticks` tests; M1–M6 suites unchanged).
- **Boundary guards:** `check-boundary: PASS (3/3 guards)`
  (`make check-boundary`).
- **Texture baker:** `make textures` regenerated
  `src/platform/platform_textures_data.h` byte-identically
  (`sha256 e38ee8a7400a34813e52bd33003590b7e56364455ae6909d49933236130e9544`);
  Stage 1 catalog has **15** entries / **56,384** static texture bytes
  (existing 11 + `PARKA`/`TROUSER`/`PACK`/`GOLEM`, 1,024 bytes each).
- **Wii builds:**
  - `build/nightfire_wii.dol` (shipping) sha256
    `253b44a1dcbf8c8c4c40b832f24e1254b54fbd362ea83db1d7340ca49ee26c18`
  - `build-capture/nightfire_wii_capture.dol` sha256
    `f66821a24ecec9fb6c295c5ada862b4f426f556f25908e0ed08026683af0450e`
  - `build-showcase/nightfire_wii_showcase.dol` sha256
    `80ba33a41b7580b9c8938ce7a60b2d41249985729ee613543b335215dde48264`
  - `make all`, `make capture`, and `make capture-showcase` all built cleanly.

## Showcase Camera Constants (presentation-only, `#ifdef NF_CAPTURE_SHOWCASE`)

- Hero window: `SHOWCASE_HERO_START = 150`, `SHOWCASE_HERO_POSE = 60`,
  `SHOWCASE_HERO_RADIUS = 3.4f`, `SHOWCASE_HERO_HEIGHT = 1.40f`,
  `SHOWCASE_HERO_LOOK_Y = 0.92f`; four 60-tick poses front → 3/4 → side →
  back around the player.
- Enemy window: `SHOWCASE_ENEMY_START = 420`, `SHOWCASE_ENEMY_POSE = 30`,
  `SHOWCASE_ENEMY_RADIUS = 3.4f`, `SHOWCASE_ENEMY_HEIGHT = 1.35f`,
  `SHOWCASE_ENEMY_LOOK_Y = 0.95f`; four 30-tick poses around the first alive
  enemy using the same player-facing direction as the golem body.
- Only presentation camera position/look are overridden; compiled out of
  shipping and standard capture builds.

## Stage 1 Captures

All paths under `specs/008-reference-art-upgrade/captures/`.

| File | Build | Dolphin frame | Verifies | sha256 |
|------|-------|---------------|----------|--------|
| `s1_hero_front_frame160.png` | showcase | 160 | Hero front: cap crown + brim, parka/collar, trousers/boots, face cue, right-hand lantern body + warm glow | `c5574b5bb943b83f4d73c83d5657cae1f579b004af9e7b84f4247af1c9ee9136` |
| `s1_hero_threequarter_frame220.png` | showcase | 220 | Hero 3/4: layered parka/collar, sleeves/gloves, pack/bedroll, lantern anchor/glow | `bdc1f190917f0fd2b6f4ba3b35bb4dca2c0f0f1136c445d69978ec73cfa2bb70` |
| `s1_hero_side_frame280.png` | showcase | 280 | Hero side: cap brim, face/nose cue, pack + horizontal bedroll, boots/knees | `a37dfb6c5804f91e3fcb8831342a13859a946d2698b58a02e2ca820efa1805da` |
| `s1_hero_back_frame340.png` | showcase | 340 | Hero back: backpack/flap/bedroll, parka/legs/boots, lantern glow; campfire clearly brighter than lantern | `882e266698c0b15a979adf06222e9f6703ed5bed0fd01af980d2f86feed1b5ea` |
| `s1_enemy_front_frame420.png` | showcase | 420 | Golem front: head/brow, hunched torso, asymmetric shoulders, arms/legs, two ember eyes facing player | `196d17c50d235d0513ca65615608ba2025f1bb47b15cd75279e6b1329b62403d` |
| `s1_enemy_threequarter_frame450.png` | showcase | 450 | Golem 3/4: faceted rock masses, back plates, ember eyes, player-facing body | `5cdace698eadbbecd90bd3540265db72bdd8b3ae7670b338a22f6cdc455b6268` |
| `s1_enemy_side_frame490.png` | showcase | 490 | Golem side/back silhouette: hunched mass, shoulder/back plates, ember eye visible in darkness | `0d69177ddfb7ca3860d7e085e908eeff6ad0ddda49b602d3cddb3b7a2a3918a4` |
| `s1_enemy_back_frame520.png` | showcase | 520 | Golem back: dark silhouette/back plates readable against horizon; no body/glow corruption | `da80d199cc4965c2e2f22693262d3d6866350dd7b4c3028ccf83ce238ebd336b` |
| `s1_gameplay_chase_frame060.png` | capture | 60 | Normal chase camera: hero, campfire, HUD, forest decor, warm center/cool night | `ba1549f28c8511243cf2217202c90f44d9a5b73e40c5aa0161fed25678c45ca0` |
| `s1_gameplay_chase_frame300.png` | capture | 300 | Gameplay with multiple enemy silhouettes, pickups, HUD and hero at gameplay distance | `cd31e726f6dac42b62ccc6c2e655c457ff48ac9060e7c99b533a12464f26d5a1` |
| `s1_gameplay_chase_frame450.png` | capture | 450 | Gameplay chase near fire + enemy silhouette, wood pickups, readable HUD/hero | `f81a04ac32627514aae7d189b4be75b9d6544a8a5564b9e8af70e6703b475d61` |
| `s1_mode_select_frame020.png` | capture | 20 | Mode select backdrop: no player/enemy/lantern light; forest + campfire behind UI | `8a772199a284adfddf3dc0f7272a2f36c4cdbd71d357b7142332984edcb10a25` |

Frame-number notes: the selected showcase frame dumps fall inside the
corresponding `anim_tick` pose windows (`160 ∈ [150,210)`, `220 ∈ [210,270)`,
`280 ∈ [270,330)`, `340 ∈ [330,390)`; `420 ∈ [420,450)`, `450 ∈ [450,480)`,
`490 ∈ [480,510)`, `520 ∈ [510,540)`). Frame-dump indices were checked
empirically against the rendered poses rather than assumed; standard capture
frames 20/60/300/450 show menu and gameplay as expected.

## Hero Checklist (SC-038 / US1)

- [x] Stocky low-poly woodsman silhouette reads at gameplay distance
  (`s1_gameplay_chase_frame060.png`, frame 300/450).
- [x] Cap crown + forward brim visible from front/side
  (`s1_hero_front_frame160.png`, `s1_hero_side_frame280.png`).
- [x] Layered orange parka with collar; sleeves/gloves distinct
  (front/3-4 frames).
- [x] Olive trousers with knee/boot separation; dark boots (front/side frames).
- [x] Backpack + horizontal bedroll visible from side/back
  (`s1_hero_side_frame280.png`, `s1_hero_back_frame340.png`).
- [x] Face/nose cue gives clear facing without HUD (front/side frames).
- [x] Right-hand lantern body + warm core glow visible; mesh, additive glow,
  and `GX_LIGHT1` all call the single shared
  `platform_models_player_lamp_world()` anchor with the M7 side/fwd/y math.
- [x] Lantern light strictly dimmer than lit campfire (back frame 340 shows
  localized lantern pool vs broad bright campfire; carried forward unchanged
  from M7: `PLATFORM_LAMP_RADIUS == 6.5f`,
  `PLAYER_LAMP_INTENSITY_FRAC == 0.55f`, clamp below campfire flicker); zero
  on mode select (`s1_mode_select_frame020.png`, no player/lantern light).
- [x] Wood bundle hidden at 0 carried (all scripted captures keep
  `carried_count == 0` because the unchanged capture timeline performs no
  pickup input; no bundle geometry visible). Count mapping verified by
  `test_m8_visual_bundle_sticks` for 0..limit (e.g. `0→0, 1→1, 4→2, 8→4`,
  limit 8), zero-limit safety, monotonicity for limits 1..16, and
  determinism. The model derives stick count each frame from
  `visual_bundle_sticks(gc->carried_count, es->balance.carry_limit)` (no
  cached count) and draws 0..4 prism segments, so it updates on pickup/stoke
  and resets with the new session.
- [x] No changes to movement, collision, carry rules, controls, or HUD
  (M1–M6 host suites unchanged; capture gameplay timeline unchanged).

## Enemy Checklist (SC-039 / US2)

- [x] Faceted rock-golem with distinct head/brow, torso, asymmetric
  shoulders, upper/forearm limbs, legs, and back plates; no two-box silhouette
  (front/3-4 frames).
- [x] Deterministic per-slot variation (hash-derived scale 0.90..1.12,
  shoulder asymmetry, plate offsets/yaw, arm lean) preserves species
  readability (front/3-4 frames from `visual_hash2(slot_index, salt)`).
- [x] Body yaw and both ember-eye anchors share the player-facing `(dx,dz)`
  vector with a safe coincident fallback; ember eyes visible in front/3-4.
- [x] Every alive enemy draws its dark silhouette and additive ember eyes
  regardless of light radius (renderer does not cull by light radius;
  front/3-4 and gameplay frames).
- [x] Destroyed enemy leaves zero body/eye/glow remnants: both
  `platform_models_enemies_opaque()` and `platform_models_enemy_eyes()` skip
  every slot with `!e->alive`; existing M4 destroyed-enemy/core tests pass
  unchanged.
- [x] Spawns/counts/movement/harassment/contact/enemy determinism unchanged
  (M4/M6 tests all pass; no simulation files changed).

## Determinism (Stage 1)

Two cold-boot runs of `nightfire_wii_showcase.dol` with fresh temporary
Dolphin user directories produced frame dumps with identical content for every
complete overlapping frame: frames **1–760** byte-identical (sha256 match on
all 760 files; 0 mismatches). Run 2 stopped early at frame 761 with a
truncated 57,344-byte final PNG that is not a complete decoded frame and was
excluded; run 1 continued to 863 frames. Sampled Stage 1 frames 20, 60, 150,
160, 220, 280, 300, 340, 420, 450, 490, 520 all matched exactly between runs.

## Stage 1 Performance / Real Wii

- No visual slowdown/regression observed while producing Stage 1 captures;
  the full max-entity OSD performance session is scheduled for T033.
- **Real-Wii sign-off: pending** — no physical Wii/Nunchuk available; do not
  claim hardware acceptance.

## Stage 1 Provenance / Credits

- `assets/visual/CREDITS.md` updated with Stage 1 `PARKA`/`TROUSER`/`PACK`/
  `GOLEM` procedural texture entries and hero/golem faceted geometry entries;
  third-party assets remain `None`; inspiration images remain aesthetic
  reference only (never loaded/shipped/copied).

---

# Stage 2 Acceptance — Campfire, Environment, Lighting and Atmosphere

## Stage 2 Implementation Status (T022–T029 provisional)

Stage 2 began only after Stage 1 acceptance above was recorded. T022 tests
were restored first and observed failing before T023 implemented the decor
layout; after T023–T027, host tests passed `182 test(s) run, 0 failed` and
`check-boundary: PASS (3/3 guards)`. `make all`, `make capture`, and
`make capture-showcase` built cleanly.

- T023 decor layout: `MAX_DECOR 160`, `DECOR_TARGET_COUNT 144`,
  `DECOR_PINE_RING_COUNT 48`, seven `DecorKind` values, deterministic
  angular-sector pine ring + mixed scatter with inner-band restriction and
  lantern cap 4.
- T024 textures: `make textures` deterministic; 20-entry catalog, 67,648
  static bytes; all existing 15 arrays unchanged; FLAME/SMOKE 32×32 white
  silhouettes with validated alpha/borders.
- T025–T026 models: `platform_models_campfire_opaque/smoke/additive`,
  `platform_models_decor_opaque/glows`, `platform_models_props` added with
  fixed-count `platform_mesh` emission, no heap, no EGM writes, no `CoreRng`.
- T027 renderer: opaque pass (ground, campfire, decor, non-menu props/hero/
  enemies) → alpha smoke pass (`GX_BM_BLEND`, `SRCALPHA`/`INVSRCALPHA`, depth
  LEQUAL, depth write off, unlit) → additive pass (campfire flames/embers/
  glow, decor lantern glows, non-menu hero glow/enemy eyes/sparks) → 2D UI;
  fallback path still only `draw_flat_scene`.
- T028 showcase campfire window (`#ifdef NF_CAPTURE_SHOWCASE`):
  `SHOWCASE_CAMPFIRE_START = 540`, `SHOWCASE_CAMPFIRE_SPAN = 60` (one orbit
  per 60 ticks), `SHOWCASE_CAMPFIRE_RADIUS = 3.8f`,
  `SHOWCASE_CAMPFIRE_HEIGHT = 2.05f`, `SHOWCASE_CAMPFIRE_LOOK_Y = 0.82f`;
  presentation camera only, compiled out of shipping/capture builds.

### Provisional T029 captures

All paths under `specs/008-reference-art-upgrade/captures/`.

| File | Build | Dolphin frame | Provisional verification | sha256 |
|------|-------|---------------|--------------------------|--------|
| `s2_provisional_campfire_orbit0_frame545.png` | showcase | 545 | Campfire close-up orbit angle 0: stone-ring boulders, crossed tapered logs, ash/coal, layered flame, embers, halo; smoke present above flame | `af62486ea4bb92d9d6630031d301706fb049170d619c90cbef50d7ac6df48b79` |
| `s2_provisional_campfire_orbit1_frame560.png` | showcase | 560 | Orbit angle 1: faceted ring silhouette, log charred ends, inner glow/flame layers | `ca199ae2c1545af0b7a02a7fa72e6b1a2989ae727ebc0162488463931e1fb24c` |
| `s2_provisional_campfire_orbit2_frame575.png` | showcase | 575 | Orbit angle 2: ring/log facets, pine perimeter backdrop, decor visible around clearing | `16fb44be6f10b0f895014893dec441029c75699c0dfb63bad89822a9a08fc24d` |
| `s2_provisional_campfire_orbit3_frame590.png` | showcase | 590 | Orbit angle 3: full campfire composition from opposite side | `9f8d3265c41c1ab3d748b4bc7fbe8f909f4652cf0c687849e3672c24e86951e6` |
| `s2_provisional_mode_select_frame020.png` | capture | 20 | Mode-select diorama: forest perimeter + campfire backdrop, no player/enemy/lantern light | `6925b0f4817926e7c0d942a5a726a58d36a70b0e9620ab9acfdf510ab6297a1b` |
| `s2_provisional_gameplay_chase_frame060.png` | capture | 60 | Gameplay chase: hero, campfire, forest perimeter, pickups, HUD readable, open playable center | `234f9ef1c46cbb6c5d70b360e8a65706a89a798736dd792987c1cb7f65b062fd` |
| `s2_provisional_gameplay_chase_frame450.png` | capture | 450 | Gameplay chase: multiple enemy silhouettes, decor categories around clearing, campfire anchor | `c4f9aec0cdb948a1c55628caa64206b2383b83fbadeeafafbd7c94e3fa32cba5` |

Provisional §7.2 checks: irregular faceted stone ring, `4–5` tapered crossed
logs with charred ends and coal faces, low ash bed, multi-layer angular flame
cutouts + embers + additive halo, smoke pass active and depth-tested,
fuel-driven intensity passed read-only from `gc->campfire_light`, dense pine
perimeter on all sides with boulders/fallen logs/grass/bushes/mushrooms/
lantern posts, open playable center (decor layout tests cover keep-out 6.0,
prop clearance 2.5, spacing 1.6, seed determinism), no simulation/core RNG
changes. Provisional atmosphere note: the close-up halo/flame is
over-bright and smoke is subtle; T030–T031 will tune light/fog/glow/smoke
balance before final Stage 2 capture acceptance.

Provisional §7.2/§7.3 full matrix, pause/game-over/low-fuel/fallback,
determinism, performance, and final Stage 2 acceptance remain scheduled for
T030–T035.

---

# Stage 2 Final Acceptance — T030–T038 (2026-12-27)

**Status: ACCEPTED** (real-Wii hardware sign-off remains **pending**).
Stage 1 acceptance above was recorded before Stage 2 implementation and
remains unchanged; Stage 2 finalization and captures followed it.

## Final Verification Results

- **Host tests:** `env -u DEVKITPPC -u DEVKITPRO make test` —
  `182 test(s) run, 0 failed, 0 assertion failure(s)` (M1–M7 unchanged,
  M8 palette/mesh/decor/visual-bundle tests pass).
- **Boundary guards:** `make check-boundary` —
  `check-boundary: PASS (3/3 guards)` (hardware headers in core, heap
  allocation in core/platform frame code, banned nondeterminism in core).
- **Texture regeneration:** `make textures` run twice after final capture
  work; `src/platform/platform_textures_data.h` byte-identical before/after
  and across repeat runs, sha256
  `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`.
  Catalog: 20 entries, `67,648` static bytes; FLAME/SMOKE are 32×32 white-RGB
  silhouettes with validated alpha, tinted per vertex by palette roles.
- **Wii builds** (`make all`, `make capture`, `make capture-showcase`, all
  built cleanly after the final texture regeneration; `make all` and
  `make capture` do not define `NF_CAPTURE_SHOWCASE`):
  - `build/nightfire_wii.dol` (shipping) sha256
    `ee414fb8e261e4bb21c54b19483673aa23a16f7d712679deb6ae9bca82a4d916`
  - `build-capture/nightfire_wii_capture.dol` sha256
    `bf3c5c5ba5ee2e8f22aea320f5c8291d22f94df159fc1feeb09a7a8f81024e5f`
  - `build-showcase/nightfire_wii_showcase.dol` sha256
    `d4f326a099b59937a40771f69868991004bf4474300f781688ae19da0a6927d9`

## Final Tuning Applied (T030–T031)

- Lighting/fog/vignette: linear fog `FOG_START_DIST = 14.0f`,
  `FOG_END_DIST = 44.0f`; warm orange/amber `GX_LIGHT0` diffuse
  `0xFFA85AFFu`, `CAMPFIRE_LIGHT_GAIN = 0.82f` against cool blue-black
  ambient; `GX_LIGHT1` lantern remains radius `6.5`, intensity fraction
  `0.55`, clamped below campfire flicker and black/off on menu; exactly two
  hardware lights, no shadows/AO/bloom/volumetrics.
- Atmosphere/emissive: menu camera `CAMERA_MENU_LOOK_SHIFT = 6.4f` places the
  campfire at the right margin beside the mode cards; four layered FLAME
  billboards (sizes 0.80/0.66/0.50/0.34, alphas 95/72/68/78) plus hot core
  prism and two halo billboards (`outer_half 2.55`, alphas 105/62);
  10 smoke billboards (alpha 180, sizes 0.62+1.05, rise 3.35) in the separate
  alpha pass; lower palette-role mixes on textured surfaces keep ash, bark,
  stone, pine, and wood facets readable while warm fire stays the anchor.
- Final white-RGB FLAME/SMOKE textures fixed the provisional over-saturated
  colored tiles; final `s2_*` captures below supersede the provisional
  `s2_provisional_*` captures (kept for history).

## Final Stage 2 Capture Matrix (quickstart §7.1)

All paths under `specs/008-reference-art-upgrade/captures/`. Frame-dump
indices match the tick sequence 1:1 (verified empirically: 20 mode-select,
60 gameplay, 550–590 campfire showcase orbit, 603–661 pause, 2874 game
over). Standard/showcase frame PNGs are 824×480; OSD screenshots are
cropped 1280×1016 host window captures.

| File | Build | Frame | Verifies | sha256 |
|------|-------|-------|----------|--------|
| `s2_campfire_orbit0_frame550.png` | showcase | 550 | Campfire close-up orbit 0: faceted boulder ring, crossed bark/charred logs, ash/coal, layered angular flame, embers/halo, smoke | `b9aa8dcf9f505d8d0eb9d5a62e3c74dbd66a6c89e5d4d3b59a35ca16c9f75379` |
| `s2_campfire_orbit1_frame560.png` | showcase | 560 | Orbit 1: stone-ring silhouettes, tapered log ends, warm core/flame layers | `d194d32946d2645d120ca46fe1cb89d3434d8efbd382e062d29f00f3288edd88` |
| `s2_campfire_orbit2_frame575.png` | showcase | 575 | Orbit 2: ring/log facets, smoke column, pine/boulder/lantern perimeter | `6446a509a8f43a423034874b80333f3c3f1a96512614e31f1a3efabeadfd486e` |
| `s2_campfire_orbit3_frame590.png` | showcase | 590 | Orbit 3: full campfire composition from opposite side | `50f9e1d2d1601314b49938df06ae64da6ebc054af98e3914733e13f177b2dce8` |
| `s2_mode_select_frame020.png` | capture | 20 | Mode-select diorama: forest perimeter + campfire at right margin behind three mode cards; no hero/enemies/props/lantern light | `ede30b6caaf42b5311ebb5d523b051c7608a8a074d83a33fc87c503b4476dac4` |
| `s2_gameplay_chase_frame060.png` | capture | 60 | Gameplay chase: hero, campfire, pine/boulder/log/grass/bush/mushroom/lantern decor, pickups, HUD readable, open center | `80b66c3f441f082cb45006fcbf2a999c2de461ff386e4752014832dd3ca31604` |
| `s2_gameplay_chase_frame300.png` | capture | 300 | Gameplay chase: multiple golem silhouettes/ember eyes, props, forest depth, warm center/cool falloff | `a18f47a9de6a3cb1b79440e79c34bd635148e9f25575da5618b1f9aa03828766` |
| `s2_gameplay_chase_frame450.png` | capture | 450 | Gameplay near fire: hero/lantern subordinate, fire anchor, enemies, wood pickups, readable HUD | `9490e2c8d0c5ca728bdc87ddf243b9968b7a840e6f3946d6507a630ec3d10ec1` |
| `s2_pause_frame620.png` | capture | 620 | Pause inside frozen window 603–661: dim overlay, `PAUSED`, four items, frozen scene/camera/smoke/embers | `23511f5fa6d30fa24e49c6949d223730ae09236381093b511d81351c490a922c` |
| `s2_low_fuel_frame2550.png` | capture | 2550 | Low-fuel gameplay: flames/glow/embers/smoke reduced with fuel; fire still brightest lit anchor | `afc1e6d2702152757d36ab02e64aa777241c6e516d3fd7c481f612fe19bc2bc7` |
| `s2_low_fuel_frame2750.png` | capture | 2750 | Near-zero fuel gameplay: coherent low embers/coal floor, no bright bloom, HUD/hero readable | `6e7d66ccb88c809b2ca4727721a3439e87f7826e1475bed278a523223d115396` |
| `s2_game_over_frame2874.png` | capture | 2874 | Game over (frozen from 2874): near-zero fire coherent, `GAME OVER`, time/mode/best, two items | `0633d21cff4a9feb6b7e263b7f6ca5880ca79ebd3e8d85ae969e41d4c39c7f1c` |
| `s2_fallback_menu_frame020.png` | forced-fallback diagnostic | 20 | Flat-color menu/backdrop + primitive text/HUD; no crash/garbage | `2eda1c1c996635691d88b61f16c076beca452165e2908291bebbb0b8c657041b` |
| `s2_fallback_gameplay_frame060.png` | forced-fallback diagnostic | 60 | Flat-color gameplay scene + primitive HUD; playable | `0f0b835a9b9816dfeb89aa14aa0a795ca0bd3673644224522465bfdd069900e1` |
| `s2_fallback_pause_frame480.png` | forced-fallback diagnostic | 480 | Flat-color pause inside frozen window 474–505 with primitive overlay | `c5ff9c6e7dd6985e36f648db41ff4f7eec4ff71a9d98097a9db7fbb6ddeeefe7` |
| `s2_fallback_gameover_frame2235.png` | forced-fallback diagnostic | 2235 | Flat-color game-over inside frozen window 2235–6691; no crash/garbage | `5bb7210a41213dd5d0b85f66fc5787c779fc3488991629f052a2211b8d0caae2` |

## Determinism, Freeze, and Screen-State Audit (T032–T033 / §8)

- Two cold-boot runs (A and B) of final
  `nightfire_wii_capture.dol` with fresh temporary `-u` directories,
  frame dump enabled, `EmulationSpeed=0.0`:
  - **Valid overlap frames 1–3653: byte-identical, 0 differing frames**
    (sha256 on every PNG). Run A's last dumped frame 3654 was truncated at
    process stop (24,576 bytes vs complete 46,281 bytes in B) and is excluded;
    run B complete frames ran through 5363 (5364 was a zero-byte file at
    stop).
  - **Pause window 603–661 (59 frames):** every frame in both runs has the
    single hash `23511f5fa6d30fa24e49c6949d223730ae09236381093b511d81351c490a922c`;
    frame 662 resumes and differs from the pause frame (identical across A/B
    as part of the overlap).
  - **Game-over window:** run A frames 2874–3653 (780 complete frames) and
    run B frames 2874–5363 (2,490 complete frames) all share the single hash
    `0633d21cff4a9feb6b7e263b7f6ca5880ca79ebd3e8d85ae969e41d4c39c7f1c`.
  - Selected capture frames (20, 60, 300, 450, 620, 2550, 2750, 2874) are
    byte-identical between both runs (all within the 1–3653 overlap).
- Screen-state audit: `anim_tick` increments only on `MODE_SELECT`/`PLAYING`;
  walk phase advances only while `PLAYING` and freezes on PAUSED/GAME_OVER
  (reset on menu/new session); camera pose freezes on non-menu/non-playing
  screens and resumes from PAUSED without jump; menu renders campfire/decor/
  smoke only with no props/hero/enemies and lantern light forced off
  (`!menu`); pause/game-over freeze confirmed above on the final build.
- Seed determinism: M8 decor layout tests confirm identical layout for the
  same seed and deterministic variation across seeds (including fallen logs/
  pine ring/capacity edges) with gameplay EGM untouched; no `CoreRng`/wall
  clock is used in presentation.

## Maximum-Entity Performance (T033 / §9)

- Temporary diagnostic build `build-perf/nightfire_wii_perf.dol` (not
  shipped), sha256
  `2289d2ed6be646bfc6a797cce04a88cc97895bfaa75392e93f83272ec8010f84`,
  built from temporarily patched defaults/simulation: `enemy_count = 16`,
  `prop_count = 64`, spark burst size 128 with an all-128-slot active burst
  each tick, base drain 0.25/s, difficulty factor 0.0 (kept alive for the
  run); 144 decor instances, smoke + additive passes, max fuel declining.
  `src/core/elephant_state.c` and `src/core/sim.c` were restored
  byte-identically (`cmp`) after building; final shipping/capture/showcase
  builds are unaffected.
- Dolphin 2609b (Qt), JITARM64 SC, Metal backend, HLE audio; macOS 27.3.1
  arm64 (Apple silicon). OSD enabled through fresh user-dir
  `Config/GFX.ini [Settings] ShowFPS/ShowVPS/ShowSpeed/ShowSpeedColors = True`.
  Host window capture 1280×1016; standard frame dump 824×480.
- Samples (real-time emulation):

| Sample | Session / fuel | Speed | Max | FPS | VPS | Screenshot | sha256 |
|--------|----------------|-------|-----|-----|-----|------------|--------|
| 1 | 00:56 · 85/100 | 100% | 389% | 45.99 | 59.94 | `s2_perf_osd_maxentities_56s.png` | `2a8d3d40664345548110246f82e2441524f60a2cca6ad8dfe3eb13b719db97cc` |
| 2 | 01:03 · 84/100 | 100% | 371% | 44.74 | 59.94 | `s2_perf_osd_maxentities_63s.png` | `4527df94346e732eeac371641f522894ffd9691d2cb93729ff35661da17f17bf` |

- Result: **Speed 100% and VPS 59.94 sustained through the >60-second
  maximum-entity session**; host FPS 44.74–45.99 (same host-compositor
  behavior documented in M7; VPS/Speed show emulated 60 Hz pacing holds, no
  repeated drops/stalls). No presentation degradation was applied (decor
  stayed 144, ground 16×16, embers 24, smoke 10, both glow layers).
  Real-Wii performance remains pending hardware sign-off.

## Fallback Verification (T034 / §10)

- Method: temporarily forced `s_v.textures_ok = false; s_v.ui_ok = false;`
  immediately after init in `platform_render_init()` (diagnostic only, not
  committed/shipped), built
  `build-fallback/nightfire_wii_fallback.dol`, sha256
  `1e70cf29cc1ebe06c6aaf46e845cad609ce9f9a06b6fd5b866577aedebd66d44`;
  restored `src/platform/platform_render.c` byte-identically (`cmp` against
  backup; final source sha256
  `1a986ace09bbbf6e0bad260bae79d54b7ab7ac3092ace039a002018090fe375b`).
- Ran cold-boot frame-dump run through menu → gameplay → pause → game over:
  menu frame 20, gameplay 60, pause window frames 474–505 (captured 480),
  game-over window 2235–6691 (captured 2235; single frozen hash through
  6691, 6692 was a zero-byte stop artifact). Captures
  `s2_fallback_*` listed above show flat-color scene + primitive HUD/text
  with no crash, garbage, or uninitialized rendering.
- Static audit: `draw_textured_scene()` (the only caller of M8
  `platform_models_*` functions) is invoked only inside `if
  (s_v.textures_ok)`; the false branch calls only `draw_flat_scene()` and
  `begin_2d_fallback()`/`draw_fallback_overlay()`. No M8 textured call is
  reachable when `textures_ok == false`. Fallback constants retained;
  shipping/capture/showcase never force the diagnostic flags.

## Stage 2 Acceptance Checklist (quickstart §7.2–§7.3 / SC-041..SC-046)

### §7.2 Campfire and environment

- [x] Irregular faceted boulder ring (12 hash-varied boulders ~radius 1.1
      with varied heights/yaws/tones; `s2_campfire_orbit*`).
- [x] 5 chunky tapered crossed logs with bark, charred ends, coal faces
      (`s2_campfire_orbit*`).
- [x] Low faceted ash bed (`s2_campfire_orbit*`, low-fuel/game-over frames).
- [x] Layered angular FLAME cutouts (orange/amber/core) + ember billboards +
      additive halo; motion derived from `anim_tick`/hash.
- [x] Separate alpha smoke pass visible above flame, depth-tested/occluded,
      no additive wash on HUD (`s2_campfire_orbit*`, gameplay frames).
- [x] Flames/glow/embers/smoke read fuel-driven `gc->campfire_light` read-only;
      low-fuel 2550/2750 shrink/dim; game-over 2874 near-zero coherent.
- [x] Dense pine perimeter on all sides; boulders, fallen logs, grass tufts,
      bushes, mushrooms, lantern posts (cap 4) in captures and decor tests.
- [x] Open playable center/lanes; decor layout tests enforce fire keep-out
      6.0, prop clearance 2.5, min spacing 1.6.
- [x] Same seed identical / different seed deterministic variation; decor
      tests cover both and EGM gameplay state is unaffected.
- [x] Decor/campfire never affect collision, spawns, fuel, scoring, controls,
      or `CoreRng` (M1–M7 host suites unchanged; presentation reads EGM as
      `const`).

### §7.3 Lighting and atmosphere

- [x] Warm orange/amber firelit pool, surrounding objects/forest fall into
      deep cool blue-black (gameplay/mode-select captures).
- [x] Faceted planes show distinct highlight/shadow values (hero/golem/
      campfire/decor close-ups; flat face normals).
- [x] Two hardware lights only (`GX_LIGHT0` campfire, `GX_LIGHT1` lantern);
      no shadows/AO/bloom/volumetrics.
- [x] Lantern local pool visible away from fire, strictly subordinate to lit
      campfire; menu lantern light off (mode-select frame, constants/tests).
- [x] Fog, vignette, smoke, embers, glow deepen mood without obscuring HUD,
      pickups, hero, or active enemies (gameplay chase frames; smoke pass
      before additive/UI).
- [x] Pause/game-over frozen; menu orbit readable and clip-free (hashes
      above; `s2_mode_select_frame020.png`).
- [x] Hero, pickups, enemies, HUD readable across menu, playing, paused,
      game-over, low-fuel states.
- [x] 4:3 824×480 layout and pixel UI unchanged.

### Acceptance criteria

- [x] **SC-041:** campfire close-ups show all required elements; brightest
      anchor when lit and responsive to fuel (550–590, 2550/2750, 2874).
- [x] **SC-042:** gameplay/mode-select show environment categories framing
      an open center; same-seed captures match, seed layout tests deterministic.
- [x] **SC-043:** warm center/cool falloff, visible smoke/embers/glow, hero
      lantern visibly dimmer than campfire in all lit frames.
- [x] **SC-044:** host tests/boundary/EGM pins pass unchanged; repeated
      cold-boot captures identical (frames 1–3653) and freeze windows frozen.
- [x] **SC-045:** >60 s max-entity session holds Speed 100%/VPS 59.94 with no
      sustained frame drops; fallback path playable with no crash/garbage.
- [x] **SC-046:** provenance documented; no copied reference-repo/inspiration
      artwork in `src/`, `assets/visual/`, generated headers, or builds.

## Provenance and Credits Confirmation (T036–T037)

- `docs/art-direction.md` records M8 guardrail clarification matching
  `contracts/visual-assets.md` §4 (fixed-count immediate-mode vertex emission
  allowed; dynamic mesh buffers, heap vertex/index arrays, external loaders,
  runtime decoders, and cached mutable mesh banks banned), palette roles,
  faceted model families, pass order, final constants, and
  reference-inspiration-only provenance.
- `assets/visual/CREDITS.md` lists all M8 textures (`PARKA`, `TROUSER`,
  `PACK`, `GOLEM`, `BARK`, `PINE`, `ASH`, `FLAME`, `SMOKE`), all M8 geometry
  classes (hero, rock golem, campfire, environment dressing, pickups), the
  inspiration note covering the six `assets/inspirations/*.jpeg`, and
  **Third-party assets: None**.
- Tree audit: `src/` and `assets/visual/` contain only `.c`/`.h` source and
  `.md` credits (zero image files); no code/tool/Makefile reference to
  `assets/inspirations`; final DOLs contain zero `inspirations` /
  `assets/inspirations` path strings; no reference images are loaded or
  shipped. Only `src/platform/platform_save.c` uses file I/O (`fopen`/
  `fread`, save data); no runtime texture/model image decoders.
- Deterministic procedural baker confirmed above (`make textures` repeat
  byte-identical, 20 entries / 67,648 bytes).

## Real Wii

- **Pending** — no physical Wii/Nunchuk or capture hardware available on this
  host. Manual sign-off per quickstart §11 (menu navigation, pause/dash/stoke,
  TV gamma/contrast, real 60 Hz check) remains open; do not claim hardware
  acceptance.

## Final Status

- Stage 1: **ACCEPTED** (evidence above, recorded before Stage 2 work).
- Stage 2: **ACCEPTED** in host/Dolphin validation on final build hashes;
  real-Wii hardware sign-off **pending**.
- T030–T038 complete; T001–T038 all marked `[X]` in `tasks.md`.
