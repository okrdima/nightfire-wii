# Night Fire Wii — single top-level Makefile (one Makefile drives both targets).
#
#   make all             cross-compile build/nightfire_wii.dol  (requires devkitPro)
#   make test            build + run host unit tests with native clang (no devkitPro)
#   make pcm             regenerate src/platform/platform_audio_pcm.h from
#                        the assets/audio/ WAVs (host tool)
#   make check-boundary  static grep guards enforcing the core/platform boundary
#   make clean           remove build/ entirely
#   make help            print the target table
#
# Normative contract: specs/001-engine-skeleton/contracts/build-targets.md
# The DEVKITPPC guard lives inside the Wii branch (research D10), so host
# targets parse and run on machines without devkitPro (FR-002). `make` with
# no arguments still builds the .dol (back-compat).

.SUFFIXES:

ifeq ($(strip $(DEVKITPPC)),)

# --- devkitPro unavailable: Wii target off, host targets stay usable --------
# `all` reproduces the original parse-time guard's message at run time.
.PHONY: all clean
all:
	@echo "Please set DEVKITPPC in your environment. export DEVKITPPC=/opt/devkitpro/devkitPPC" >&2
	@exit 1

clean:
	@echo clean ...
	@rm -fr build build-debug build-capture build-showcase build-m9 build-fallback

else

# --- Wii binary: recursive wii_rules build, byte-compatible with the --------
# --- verified baseline (regression guard: FR-001) ----------------------------
include $(DEVKITPPC)/wii_rules

TARGET      := nightfire_wii
BUILD       := build
SOURCES     := src src/core src/platform
INCLUDES    := src src/core src/platform
DATA        := assets

CFLAGS      := -g -O2 -Wall -Wextra -std=c11 $(MACHDEP) $(INCLUDE) $(EXTRA_CFLAGS)
CXXFLAGS    := $(CFLAGS) -std=c++17 -fno-rtti -fno-exceptions
ASFLAGS     := -g $(MACHDEP)
LDFLAGS     := -g $(MACHDEP) -Wl,-Map,$(notdir $@).map $(LIBPATHS)
LIBS        := -Wl,--start-group \
               -lgrrlib -lpngu -lfreetype -lpng -ljpeg -lbrotlidec -lbrotlicommon -lbz2 -lz \
               -laesnd -lfat -lwiiuse -lbte -logc -lm \
               -Wl,--end-group

LIBDIRS     := $(PORTLIBS) $(LIBOGC_LIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(BUILD)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export LD   := $(CXX)
export OFILES_BIN :=
export OFILES_SRC := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES     := $(OFILES_BIN) $(OFILES_SRC)

export INCLUDE    := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                     -I$(DEVKITPRO)/libogc/include \
                     -I$(DEVKITPRO)/portlibs/wii/include \
                     -I$(DEVKITPRO)/portlibs/ppc/include \
                     -I$(CURDIR)/$(BUILD)

export LIBPATHS   := -L$(DEVKITPRO)/portlibs/wii/lib \
                     -L$(LIBOGC_LIB) \
                     -L$(DEVKITPRO)/portlibs/ppc/lib

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) build-debug build-capture build-showcase build-m9 build-fallback

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).dol: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
endif

# --- Host test runner (FR-002 / SC-001) --------------------------------------
# Native clang only — no devkitPro include paths or environment. That absence
# is what makes any hardware header in src/core/ a fatal compile error (D2).

CC_HOST     ?= clang
HOST_CFLAGS := -std=c11 -Wall -Wextra -Werror -g -ffp-contract=off -Isrc -Isrc/core
HOST_DIR    := build/host
HOST_BIN    := $(HOST_DIR)/nightfire_host_tests

.PHONY: test
test:
	@mkdir -p $(HOST_DIR)
	$(CC_HOST) $(HOST_CFLAGS) $(wildcard src/core/*.c) $(wildcard tests/*.c) -o $(HOST_BIN)
	./$(HOST_BIN)

# --- Offline audio sample baker -------------------------------------------------
# Bakes the trimmed CC0 recordings in assets/audio/ (32 kHz / 16-bit / mono,
# sources + licenses in assets/audio/CREDITS.md) into
# src/platform/platform_audio_pcm.h as const read-only arrays. Host-only
# (clang, no devkitPro); the generated header is checked in, so `make all`
# never needs this tool.

PCM_GEN     := build/wav2c
PCM_HEADER  := src/platform/platform_audio_pcm.h
PCM_INPUTS  := $(wildcard assets/audio/*.wav)

.PHONY: pcm
pcm: $(PCM_GEN) $(PCM_INPUTS)
	./$(PCM_GEN) assets/audio > $(PCM_HEADER).tmp
	@mv $(PCM_HEADER).tmp $(PCM_HEADER)
	@echo "regenerated $(PCM_HEADER)"

$(PCM_GEN): tools/wav2c.c
	@mkdir -p build
	$(CC_HOST) -std=c11 -Wall -Wextra -Werror -O2 -ffp-contract=off \
		-o $(PCM_GEN) tools/wav2c.c -lm

# --- Offline texture baker (M7) --------------------------------------------------
# Bakes the deterministic procedural textures (ground/wood/stone/cloth/enemy/
# glow/vignette + the pixel-font atlas) into
# src/platform/platform_textures_data.h as const GX-tiled RGBA8 arrays.
# Host-only (clang, no devkitPro); the generated header is checked in, so
# `make all` never needs this tool.

TEX_GEN     := build/bake_textures
TEX_HEADER  := src/platform/platform_textures_data.h

.PHONY: textures
textures: $(TEX_GEN)
	./$(TEX_GEN) > $(TEX_HEADER).tmp
	@mv $(TEX_HEADER).tmp $(TEX_HEADER)
	@echo "regenerated $(TEX_HEADER)"

$(TEX_GEN): tools/bake_textures.c src/core/pixel_font.h src/core/pixel_font.c
	@mkdir -p build
	$(CC_HOST) -std=c11 -Wall -Wextra -Werror -O2 -ffp-contract=off \
		-Isrc/core -o $(TEX_GEN) tools/bake_textures.c src/core/pixel_font.c -lm

# --- Static boundary guards (research D2) -------------------------------------
# Each guard prints its rule name; a violation lists file:line and fails.

.PHONY: check-boundary
check-boundary:
	@echo "guard 1/3: hardware headers in core"
	@if grep -rnE '#include[[:space:]]*[<"](gccore\.h|ogc|wiiuse/|grrlib)' src/core/; then \
		echo "FAIL guard 1: hardware header found in src/core/ — core must build without devkitPro (FR-003)" >&2; \
		exit 1; \
	fi
	@echo "guard 2/3: heap allocation anywhere in core or platform frame code"
	@if grep -rnE '\b(malloc|calloc|realloc|free)[[:space:]]*\(' src/core/ src/platform/; then \
		echo "FAIL guard 2: heap call found — allocation is banned in core and platform frame code" >&2; \
		exit 1; \
	fi
	@echo "guard 3/3: banned nondeterminism sources in core"
	@if grep -rnE '\b(rand|srand|time|clock|gettimeofday|mach_absolute_time)[[:space:]]*\(' src/core/; then \
		echo "FAIL guard 3: nondeterministic source found in core — use the seeded CoreRng only" >&2; \
		exit 1; \
	fi
	@echo "check-boundary: PASS (3/3 guards)"

# --- Diagnostic input-HUD build ("can't move" diagnosis) -----------------------
# Same sources plus -DNF_DEBUG_INPUT, compiled into build-debug/ so the
# shipping build/ objects and .dol are never touched (make does not track
# CFLAGS changes, so mixing variants in one build dir risks stale objects).
# Shows raw WPAD state on screen: extension type, Nunchuk stick values,
# normalized move vector, held buttons, IR. See platform_render.c.

.PHONY: debug
debug:
	@$(MAKE) all BUILD=build-debug TARGET=nightfire_wii_debug \
		EXTRA_CFLAGS=-DNF_DEBUG_INPUT

# --- Deterministic capture build (M7, contract §7) --------------------------------
# Same sources plus -DNF_CAPTURE: one sim tick per frame and a scripted input
# timeline (platform_capture.c), compiled into build-capture/ so the shipping
# objects are never touched. The real renderer still runs, so this exercises
# the same scene/UI code paths as the shipping build.

.PHONY: capture
capture:
	@$(MAKE) all BUILD=build-capture TARGET=nightfire_wii_capture \
		EXTRA_CFLAGS=-DNF_CAPTURE

# --- Diagnostic showcase capture build (M8, contract §6) ---------------
# Same sources plus -DNF_CAPTURE and -DNF_CAPTURE_SHOWCASE: deterministic
# scripted timeline plus presentation-only close-up camera windows for hero/
# enemy/campfire turnarounds. Compiled into build-showcase/ so shipping and
# standard capture objects are never touched.

.PHONY: capture-showcase
capture-showcase:
	@$(MAKE) all BUILD=build-showcase TARGET=nightfire_wii_showcase \
		EXTRA_CFLAGS="-DNF_CAPTURE -DNF_CAPTURE_SHOWCASE"

# --- Diagnostic M9 capture build (M9, contract §8) ----------------------
# Same sources plus -DNF_CAPTURE and -DNF_CAPTURE_M9: extended pure
# tick->input evidence timeline. Compiled into build-m9/ so shipping/capture
# objects are never touched.

.PHONY: capture-m9
capture-m9:
	@$(MAKE) all BUILD=build-m9 TARGET=nightfire_wii_m9 \
		EXTRA_CFLAGS="-DNF_CAPTURE -DNF_CAPTURE_M9"

# --- Diagnostic forced-fallback capture build (M9, contract §8) ---------
# Same sources plus -DNF_CAPTURE and -DNF_FORCE_FALLBACK: deterministically
# takes the existing primitive fallback path (textures/UI/font unavailable).
# Compiled into build-fallback/ so shipping/capture objects are never touched.

.PHONY: capture-fallback
capture-fallback:
	@$(MAKE) all BUILD=build-fallback TARGET=nightfire_wii_fallback \
		EXTRA_CFLAGS="-DNF_CAPTURE -DNF_FORCE_FALLBACK"

.PHONY: help
help:
	@echo "Night Fire Wii build targets:"
	@echo ""
	@echo "  all              cross-compile build/nightfire_wii.dol (requires DEVKITPPC)"
	@echo "  debug            cross-compile build-debug/nightfire_wii_debug.dol with"
	@echo "                   the on-screen WPAD input diagnostic overlay"
	@echo "  capture          cross-compile build-capture/nightfire_wii_capture.dol with"
	@echo "                   the deterministic scripted-input timeline (-DNF_CAPTURE)"
	@echo "  capture-showcase cross-compile build-showcase/nightfire_wii_showcase.dol with"
	@echo "                   scripted input + close-up camera windows (-DNF_CAPTURE_SHOWCASE)"
	@echo "  capture-m9       cross-compile build-m9/nightfire_wii_m9.dol with the"
	@echo "                   extended M9 evidence timeline (-DNF_CAPTURE -DNF_CAPTURE_M9)"
	@echo "  capture-fallback cross-compile build-fallback/nightfire_wii_fallback.dol with"
	@echo "                   forced primitive fallback (-DNF_CAPTURE -DNF_FORCE_FALLBACK)"
	@echo "  test             build + run host unit tests with clang (no devkitPro needed)"
	@echo "  pcm              regenerate src/platform/platform_audio_pcm.h from assets/audio/ WAVs"
	@echo "  textures         regenerate src/platform/platform_textures_data.h (offline baker)"
	@echo "  check-boundary   grep guards: core purity, no heap, no nondeterminism"
	@echo "  clean            remove build*/ entirely (including build-m9/build-fallback)"
	@echo "  help             print this table"