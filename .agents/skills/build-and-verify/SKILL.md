---
name: build-and-verify
description: Cross-compiles Night Fire Wii with devkitPPC, runs native macOS clang unit tests for EGM core logic, and verifies the .dol binary in Dolphin emulator.
---

# Build & Verification Pipeline (macOS Apple Silicon)

Execute these steps sequentially whenever verifying a milestone or code change:

1. **Host Core Unit Tests (`clang`):**
   ```bash
   mkdir -p build
   clang -std=c11 -Wall -Wextra -Isrc/core tests/test_egm_core.c src/core/*.c -o build/test_core && ./build/test_core
```

2. ** Cross-Compile for Wii (devkitPPC):**
   ```bash
    make clean && make 
    ```
