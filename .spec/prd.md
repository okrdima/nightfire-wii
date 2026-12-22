# PRD: Night Fire Wii (Homebrew Edition)

## 1. Overview
- **Name:** Night Fire Wii
- **Platform:** Nintendo Wii (Homebrew Channel / Dolphin Emulator)
- **Tech Stack:** C11 / C++17, `devkitPro` (`devkitPPC`), `libogc`, `GRRLIB` (3D/2D over `GX`), `libfat` (SD), `aesndlib` (audio)
- **Genre:** Arcade Low-Poly 3D Time-Attack Survival

## 2. Core Gameplay Loop
1. **Session Start:** Deterministic procedural scattering on a `60x60` clearing around a central campfire `(0, 0, 0)` using `world_seed`.
2. **Fuel Decay:** Campfire `fuel` starts at `100.0f` (`0.0f..100.0f`) and drains continuously with gradual difficulty scaling (`base_drain + session_time_sec * difficulty_factor`).
3. **Dynamic Lighting:** Point light radius (`GX_LIGHT0`) and intensity scale linearly with `campfire_fuel`.
4. **Wood Gathering:** Player ventures into darkness to collect branches/logs (carry limit: `3`, slowing movement slightly) and throws them into the fire (`+15` to `+30` fuel).
5. **Night Threats:** Shadow enemies approach from darkness; repelled by campfire brightness and player flashlight (`GX_LIGHT1`), otherwise draining fuel faster.
6. **Game Over & High Score:** Round ends when `fuel <= 0.0f`. If `session_time_sec > best_time_sec`, persist new record to SD card.

## 3. Controls (Wiimote + Nunchuk)
- **Move:** Nunchuk analog stick (`XZ` plane, `deadzone = 0.15f`).
- **Aim / Flashlight:** Wiimote IR cursor projected onto ground plane.
- **Interact / Gather / Throw Wood:** `A` button or Wiimote swing gesture (detected via `input_history` accelerometer ring buffer).
- **Dash / Repel:** `B` or `Z` button (short cooldown).
- **Pause / Restart:** `Home` or `+` button.

## 4. Elephant-Goldfish Model (EGM) Memory Architecture
- **`ElephantState`:** `world_seed`, `best_time_sec`, `session_time_sec`, `campfire_fuel`, `static_props[MAX_PROPS]`, `BalanceConfig`.
- **`GoldfishContext`:** `input_history[32]` ring buffer, `sparks[MAX_PARTICLES]` ring pool, `visible_entity_ids[MAX_VISIBLE]`, `FrameTelemetry`.

## 5. HUD & Audio
- **HUD:** Top-center fuel bar (`89 / 100`), top-right `Best: MM:SS` & current `MM:SS`, bottom-left carried logs (`0/3`).
- **Audio (`aesndlib`):** Looping campfire crackle + night ambience, one-shot SFX for pickup, fire stoke, shadow hiss, and fire out.

## 6. Persistence
- **Path:** `sd:/apps/nightfire_wii/save.bin` (16 bytes: `"NFW1"`, `uint32_t version`, `float best_time_sec`, `uint32_t crc32`).
- **Fallback:** Graceful degradation to RAM-only records if SD is absent or write-protected.

## 7. Milestones
- **M1:** Skeleton, `Makefile`, EGM core structs, 3D player cube moving via Nunchuk & rotating via Wiimote IR.
- **M2:** Central campfire, dynamic `GX` lighting tied to `fuel`, HUD bar & timer.
- **M3:** Seed-based prop/wood scattering, pickup/carry/stoke loop + spark particles.
- **M4:** Shadow enemies, flashlight repulsion, `aesndlib` audio.
- **M5:** SD card `save.bin` persistence, `wiiload` hardware testing & deadzone tuning.

## 8. Visual Direction
- **Target look:** "Emberlight Low-Poly" — a warm, fire-lit low-poly clearing at night with deep blue-black shadows, chunky pixel textures, a hero campfire, and minimal cream-on-dark UI.
- **Reference:** [emeraldpowder/NightFire](https://github.com/emeraldpowder/NightFire) is used for high-level visual/UX inspiration only; no code, assets, fonts, or audio are copied (no license found).
- **Details:** see `docs/art-direction.md` for palette, scene/camera/lighting translation to GRRLIB/GX, UI skin, and proposed visual-pass phases.

