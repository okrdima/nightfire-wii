# Night Fire Wii

An immersive, low-poly 3D survival game developed for the Nintendo Wii. Survive the night by gathering fuel for the campfire while navigating a dangerous, atmospheric environment.

## 🎮 Game Overview

In **Night Fire Wii**, you are tasked with keeping a central campfire burning to ward off threats. The game focuses on resource management, stealth, and quick decision-making.

- **Gather:** Collect wood from fallen logs to fuel your fire.
- **Survive:** Maintain the fire's light to stay safe; as the light fades, the danger increases.
- **Manage:** Balance your wood supply and move carefully between the fire and resources.

## ✨ Key Features

*   **Ember-Lit Atmosphere:** Dynamic lighting and stylized low-poly visuals create a moody, survivalist tension.
*   **Intuitive Interaction:** Visual cues and HUD feedback guide your gathering and survival actions.
*   **Survival Tension:** A constant battle against dwindling resources and encroaching darkness.
*   **Wii Optimized:** Built specifically for the Nintendo Wii hardware for smooth, 60 Hz gameplay.

## 📸 Screenshots

![Gameplay](specs/009-mood-ui-gameplay-polish/captures/m9_s1_gameplay_near_normal_frame450.png)
*Atmospheric gameplay in normal fuel conditions.*

![Carrying Wood](specs/009-mood-ui-gameplay-polish/captures/m9_s3_carry_full_frame10530.png)
*Carrying a full bundle of wood.*

![Low Fuel Atmosphere](specs/009-mood-ui-gameplay-polish/captures/m9_s3_chill_near_low_fuel_frame18360.png)
*The campfire dims as fuel runs low.*

## 🛠 Technical Stack

- **Language:** C11 / C++17
- **Target Platform:** Nintendo Wii
- **Toolchain:** [devkitPro](https://devkitpro.org/) (`devkitPPC`), `libogc`, `GRRLIB`
- **Architecture:** Uses the **Elephant-Goldfish Model (EGM)** for strictly separated persistent state (Elephant) and transient frame context (Goldfish), ensuring 60 Hz determinism and easy host-side testing.

## 🚀 Build & Test

### Prerequisites
- [devkitPro](https://devkitpro.org/) installed and configured.
- `make` utility.

### Build for Wii
```bash
make all
```

### Run the Game (Dolphin Emulator)
Run the game directly using the provided script:
```bash
./run.sh
```

### Run Host-Side Tests (macOS/Linux)
Run unit tests using your native compiler (no Wii hardware required):
```bash
env -u DEVKITPPC -u DEVKITPRO make test
```

### Boundary Verification
Verify the architectural purity (no hardware dependencies in the core):
```bash
make check-boundary
```

## 📜 License
[Copyright © 2026. All rights reserved.]
