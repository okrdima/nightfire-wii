---
trigger: glob
globs: "*.c, *.cpp, *.h, Makefile"
description: "Strict Nintendo Wii PowerPC hardware, memory alignment, GX cache, and input rules."
---

# Nintendo Wii Hardware & Memory Guardrails

1. **Zero Heap Allocation in Game Loop:** Never call `malloc`, `calloc`, `realloc`, `new`, or `free` inside the 60 Hz main loop. Use fixed-size static arrays or pre-allocated pools initialized once before the loop starts.
2. **32-Byte Alignment:** Every texture buffer, vertex/normal array submitted to `GX` / `GRRLIB`, and audio buffer MUST be 32-byte aligned via `ATTRIBUTE_ALIGN(32)` (or `memalign(32, size)` at init).
3. **CPU/GPU Cache Coherency:** Always call `DCFlushRange(ptr, size)` after modifying vertex, index, or texture buffers in CPU memory before submitting them to `GX` / `GRRLIB`.
4. **No Heavy Desktop C++:** Do not use `std::vector`, `std::map`, `std::string`, exceptions, or RTTI. Stick to C11 or minimal C++17 (POD structs, `constexpr`, templates without heap allocation).
5. **Wiimote + Nunchuk Contracts:** Apply `deadzone = 0.15f` to Nunchuk analog stick axes (`WPAD_EXP_NUNCHUK`) and smooth Wiimote IR pointer coordinates using `GoldfishContext.input_history`.
6. **Graceful SD Persistence:** Save high scores to `sd:/apps/nightfire_wii/save.bin` (16 bytes: `"NFW1"`, version, `best_time_sec`, `crc32`). If `fatInitDefault()` fails or SD is read-only, fall back silently to RAM-only session records.
