.SUFFIXES:
ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=/opt/devkitpro/devkitPPC")
endif

include $(DEVKITPPC)/wii_rules

TARGET      := nightfire_wii
BUILD       := build
SOURCES     := src src/core src/platform
INCLUDES    := src src/core src/platform
DATA        := assets

CFLAGS      := -g -O2 -Wall -Wextra -std=c11 $(MACHDEP) $(INCLUDE)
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
	@rm -fr $(BUILD)

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).dol: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
