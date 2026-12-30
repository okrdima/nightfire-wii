# Visual Assets Contract: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Scope**: Palette and geometry provenance extensions, unchanged texture
catalog, new audio provenance, UI skin, pickable/highlight cue, and updated
credits/art-direction records.

This contract layers on top of
`specs/008-reference-art-upgrade/contracts/visual-assets.md` and
`specs/007-visual-identity-pass/contracts/visual-assets.md`. All provenance,
originality, no-copy, fallback and fixed-count procedural-GX rules remain in
force. M9 adds **no** third-party visual assets and **no** new textures.

---

## 1. Provenance Policy (unchanged + M9 additions)

| Asset class | Source | License | Recorded in |
|-------------|--------|---------|-------------|
| Existing M7/M8 textures, font atlas, geometry | Original project work | Project original (CC0 1.0) | `assets/visual/CREDITS.md` |
| M9 palette roles (`FOREST_RIDGE`, `UNDERSTORY`, `PICKUP_CUE`, `UI_PANEL_EDGE`) | Original fixed values in `src/core/visual_theme.c` | Project original (CC0 1.0) | `assets/visual/CREDITS.md` |
| M9 geometry (ridge, fern, bundle polish, pickable glint/highlight, ember/smoke growth, UI solid-quad skin) | Original fixed-count primitive compositions in `src/platform/platform_models.c` / `platform_render.c` / `platform_ui.c` | Project original (CC0 1.0) | `assets/visual/CREDITS.md`, `docs/art-direction.md` |
| M9 `theft.wav` cue | Derived from existing project CC0 WAV (`enemy_hiss.wav` edit) **or** a new CC0 freesound.org recording verified by project owner | CC0 / public domain | `assets/audio/CREDITS.md` |
| Inspiration images `assets/inspirations/*.jpeg` | Aesthetic reference only | Not shipped, not copied | `assets/visual/CREDITS.md`, `docs/art-direction.md` |
| Third-party models/textures/fonts | None added | — | `assets/visual/CREDITS.md` |

Rules:
1. No pixel, geometry, shader, code, font, audio, or file from the reference
   repository or `assets/inspirations/` may be copied into `src/`,
   `assets/visual/`, `assets/audio/`, generated headers, captures outputs or
   shipped data. The six inspiration JPEGs remain development reference only
   and are never loaded by the game/build.
2. M9 additions are procedural/project original or CC0-derived with recorded
   provenance; no downloads are required by build/runtime. Offline bakers
   remain the only generated-asset path.
3. `assets/visual/CREDITS.md` and `assets/audio/CREDITS.md` are updated before
   the stage(s) that introduce the assets are accepted:
   - visual credits list the 4 appended palette roles, M9 ridge/understory/
     pickable/UI/atmosphere geometry and inspiration note;
   - audio credits list `theft.wav` with role, trim window, peak gain, source
     and license (same table/chain format as existing entries).
4. `docs/art-direction.md` records M9 layered-composition rules, palette
   role usage, ember-lit UI language, pickable-vs-decor cue, and atmosphere/
   framing guardrails (fixed counts, two lights, no heap/loaders).
5. Any future CC0 asset must include full attribution/provenance before
   commit; no new third-party assets are planned.

---

## 2. Texture Catalog — Unchanged

`src/platform/platform_textures_data.h` keeps **20 entries / 67,648 bytes**
(M7 11 + M8 9) and its baked layout unchanged; `make textures` regenerates
identical bytes (M8 sha256 stays baseline). M9 reuses existing tiles:

| Need | Existing tile(s) used |
|------|-----------------------|
| Ridge/fern/understory | `BARK`, `PINE`, `WHITE` with new palette roles |
| Pickable cue/glint/highlight ring | `WOOD`, `WOOD_DARK`, `GLOW`, `WHITE`, `PICKUP_CUE` role |
| UI skin (panels/borders/accent strips) | `WHITE` 1×1 solid + existing `FONT` atlas + `VIGNETTE` |
| Smoke/embers/flame growth | existing `SMOKE`, `GLOW`, `FLAME` tiles |

No new texture tile, atlas, font glyph, or runtime texture creation is
required. If implementation discovers a hard blocker requiring a new tile,
it must be added through `tools/bake_textures.c` (original procedural,
deterministic, offline), documented as a contract amendment with new byte
total/golden test, and reflected in `README`/credits; the default contract is
unchanged catalog.

Font remains the baked 5×7 pixel glyph table in `src/core/pixel_font.c` /
atlas (`PLATFORM_TEX_FONT`) — no new font assets.

---

## 3. Palette and Geometry Extensions

### 3.1 Palette (36 roles / 144 bytes)

Existing 32 roles keep exact RGBA bytes. Four appended roles
(`VISUAL_ROLE_COUNT == 36`, `sizeof(VisualPalette) == 144`):

| Role | Value | Purpose |
|------|-------|---------|
| `VISUAL_ROLE_FOREST_RIDGE` | `0x0E1A20FF` | Distant ridge/layered conifer silhouettes (darkest cool blue-black green, fog-faded) |
| `VISUAL_ROLE_UNDERSTORY` | `0x1C3A2AFF` | Ferns/low understory foliage distinct from pine tiers |
| `VISUAL_ROLE_PICKUP_CUE` | `0xE9D3A1FF` | Pale cut ends/highlight cue for active pickable wood (and bundle cut-end accents) |
| `VISUAL_ROLE_UI_PANEL_EDGE` | `0x8C4A28FF` | Warm ember border for unselected UI panels/cards/rows |

No color or role value from M7/M8 changes.

### 3.2 Geometry Catalog Additions (original, fixed-count procedural GX)

All geometry is emitted from existing/library `platform_mesh` primitives with
fixed loop counts, deterministic hash variation (`visual_hash2`,
`visual_unit_f32`, `visual_flicker01`), no heap, no dynamic buffers, no
external files, no runtime decoders.

| Entity | M9 composition (high-level; exact proportions in implementation) |
|--------|-------------------------------------------------------------------|
| Distant ridge silhouettes | `DECOR_RIDGE` instances: layered dark conifer/ridge shapes (stacked deterministic cone/frustum tiers + trunk/ridge mass) in `VISUAL_ROLE_FOREST_RIDGE`, hash-varied by variant/scale, positioned in ridge annulus `[0.98,1.35]*half` on extended visual ground; fog-faded; fixed counts per instance |
| Understory ferns | `DECOR_FERN` instances: low clump of fixed-count angled blade fins/frustums using `VISUAL_ROLE_UNDERSTORY`/misted pine tones, variant-driven within fixed bound; small footprint |
| Mid pine wall | Existing pine model reused for 36 mid-layer `DECOR_PINE` instances (varied scale/yaw/variant), cardinal lane windows preserved |
| Pickable props | Existing faceted branch/log segments with brighter faceting, pale cut ends in `VISUAL_ROLE_PICKUP_CUE`, plus one deterministic additive warm glint billboard per active prop (pulsing via `anim_tick`) |
| Range target highlight | One deterministic pulsing warm ring/glow billboard at the selected `wood_interact_target` prop (or campfire warm ring pulse for `WOOD_ACTION_STOKE`), `anim_tick`-driven; read-only from core target helper |
| Hero carried bundle | Existing 0–4 stick bundle refined: readable growing placement/scale from gameplay/close-up cameras, per-kind tint, pale cut-end accents in `VISUAL_ROLE_PICKUP_CUE`; hidden at 0; exact count for default limit 3 |
| Campfire atmosphere | Existing stone ring/logs/flame/glow retained; ember billboards grow 24→32 and smoke billboards 10→12 under existing deterministic salts/fixed bounds; add emphasis to warm ground pool/under-glow |
| UI ember skin | Existing `WHITE` solid quads and pixel-font atlas composed into panel borders, inner accent strips/corner ticks, selection bars; no new textures |

Provenance record: `assets/visual/CREDITS.md` geometry section must add M9
entries (ridge/fern layered composition, pickable cue/target highlight,
carried bundle polish, UI skin, ember/smoke growth) as original project work.

---

## 4. Audio Provenance — `theft.wav` and PCM Regeneration

- Add `assets/audio/theft.wav` as a distinct short one-shot theft cue (not
  the continuous proximity hiss). Either:
  1. derive it by editing/trimming the existing project CC0
     `enemy_hiss.wav` into a clearly distinct short burst (e.g. altered
     envelope/pitch/trim) and record it as CC0-derived from that file; or
  2. source a new freesound.org CC0 recording and record its trim/peak/source
     in the credits table, verifying CC0 license at integration time.
- Processing chain matches `assets/audio/CREDITS.md`: trim (Python wave or
  equivalent), mono/stereo handling, peak-normalize (gain recorded),
  `afconvert -f WAVE -d LEI16@32000 -c 1` (32 kHz/16-bit/mono), then
  `tools/wav2c.c` (1 ms edge fade for one-shots).
- Update `tools/wav2c.c` fixed `SOUNDS[]` table with the `theft` entry so
  `make pcm` emits `g_pcm_theft` in `src/platform/platform_audio_pcm.h`;
  regenerate and check in the header. `make pcm` must be deterministic and
  the header remains `const` read-only arrays (no runtime synthesis/heap).
- `src/platform/platform_audio.c` adds a seventh static voice mapped to
  `g_pcm_theft` for `AUDIO_CUE_THEFT` (value 4 appended after existing cues;
  existing 6 WAV roles/cues unchanged).
- Audio credits: add row to the sounds table with file, role, trim window,
  peak gain, source/license and note the CC0 derivation; update license
  summary text ("All seven recordings…" if a new file is added).

---

## 5. Capture / Evidence Provenance

- Before evidence reuses accepted M8 captures under
  `specs/008-reference-art-upgrade/captures/` unmodified (no recapture);
  M9 after captures live under
  `specs/009-mood-ui-gameplay-polish/captures/` with frame/tick/hash records
  in `evidence.md`.
- M9 captures are produced only from diagnostic builds (`NF_CAPTURE*`,
  `NF_FORCE_FALLBACK`), never by editing/shipping inspiration images or
  injecting EGM state.
- Provenance checks before final acceptance: grep/build checks confirm no
  runtime/build code references `assets/inspirations/` as loaded assets; no
  generated headers or `src/` contain copied reference pixels/geometry/audio;
  `assets/visual/CREDITS.md`, `assets/audio/CREDITS.md` and
  `docs/art-direction.md` contain M9 updates; capture outputs are stored only
  as permitted evidence under `specs/009-.../captures/`.
- The M8 Stage 1 acceptance record/evidence remains preserved and unchanged;
  M9 documentation layers after it.

---

## 6. Credits / Docs Update Checklist

Before Stage 1 acceptance:
- [ ] `assets/visual/CREDITS.md`: M9 palette roles, ridge/fern/understory
  geometry, campfire ember/smoke growth, atmosphere/framing note, inspiration
  no-copy note.
- [ ] `docs/art-direction.md`: layered composition/lane rules, palette role
  usage, fixed-count/two-light guardrails.

Before Stage 2 acceptance:
- [ ] `assets/visual/CREDITS.md`: UI ember skin/pickable cue/target
  highlight/carried bundle geometry notes.
- [ ] `docs/art-direction.md`: ember UI language/hierarchy and pickable cue
  rules.

Before Stage 3 / final acceptance:
- [ ] `assets/audio/CREDITS.md`: `theft.wav` row + derivation/source/license.
- [ ] `src/platform/platform_audio_pcm.h` regenerated by `make pcm` and
  checked in; `tools/wav2c.c` table updated.
- [ ] Evidence records provenance grep results and no third-party additions.
- [ ] No inspiration image or reference-derived pixels/geometry/audio copied
  into `src/`, `assets/visual/`, `assets/audio/`, generated headers or build
  outputs.
