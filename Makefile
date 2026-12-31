TOOLCHAIN := $(DEVKITARM)
COMPARE ?= 0
RELEASE ?= 1
EXPANSION := 1

ifeq (compare,$(MAKECMDGOALS))
  COMPARE := 1
endif

# don't use dkP's base_tools anymore
# because the redefinition of $(CC) conflicts
# with when we want to use $(CC) to preprocess files
# thus, manually create the variables for the bin
# files, or use arm-none-eabi binaries on the system
# if dkP is not installed on this system

ifneq (,$(TOOLCHAIN))
ifneq ($(wildcard $(TOOLCHAIN)/bin),)
export PATH := $(TOOLCHAIN)/bin:$(PATH)
endif
endif

PREFIX := arm-none-eabi-
OBJCOPY := $(PREFIX)objcopy
OBJDUMP := $(PREFIX)objdump
AS := $(PREFIX)as

LD := $(PREFIX)ld

# note: the makefile must be set up so MODERNCC is never called
# if MODERN=0
MODERNCC := $(PREFIX)gcc
PATH_MODERNCC := PATH="$(PATH)" $(MODERNCC)

ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

ifeq ($(OS),Windows_NT)
PORYSCRIPT := tools/poryscript/poryscript-windows/poryscript$(EXE)
else
PORYSCRIPT := tools/poryscript/poryscript-linux/poryscript$(EXE)
endif

ROGUEPORYSCRIPTSDIR := data/scripts/Rogue
PORYSCRIPTARGS := -fc $(ROGUEPORYSCRIPTSDIR)/Strings/poryscript_font_config.json

ifeq ($(EXPANSION), 1)
PORYSCRIPTARGS += -s ROGUE_VERSION=ROGUE_VERSION_EXPANSION
endif

ifeq ($(EXPANSION), 0)
PORYSCRIPTARGS += -s ROGUE_VERSION=ROGUE_VERSION_VANILLA
endif

ifeq ($(RELEASE), 1)
PORYSCRIPTARGS += -s ROGUE_RELEASE=1
BUILD_CONFIG := release
endif

ifeq ($(RELEASE), 0)
PORYSCRIPTARGS += -s ROGUE_DEBUG=1
BUILD_CONFIG := debug
endif

TITLE        := POKEMON EMER
GAME_CODE    := BPEE
MAKER_CODE   := 01
REVISION     := 0
MODERN       ?= 1
TEST         ?= 0
ANALYZE      ?= 0
UNUSED_ERROR ?= 0

ifeq (agbcc,$(MAKECMDGOALS))
  MODERN := 0
endif

ifeq (check,$(MAKECMDGOALS))
  TEST := 1
endif

# use arm-none-eabi-cpp for macOS
# as macOS's default compiler is clang
# and clang's preprocessor will warn on \u
# when preprocessing asm files, expecting a unicode literal
# we can't unconditionally use arm-none-eabi-cpp
# as installations which install binutils-arm-none-eabi
# don't come with it
ifneq ($(MODERN),1)
  ifeq ($(shell uname -s),Darwin)
    CPP := $(PREFIX)cpp
  else
    CPP := $(CC) -E
  endif
else
  CPP := $(PREFIX)cpp
endif

OBJ_BASE_DIR_NAME := build

ROM_NAME := pokeemerald_agbcc.gba
ELF_NAME := $(ROM_NAME:.gba=.elf)
MAP_NAME := $(ROM_NAME:.gba=.map)
OBJ_DIR_NAME := $(OBJ_BASE_DIR_NAME)/emerald_$(BUILD_CONFIG)

MODERN_ROM_NAME := emeraldrogue.gba
MODERN_ELF_NAME := $(MODERN_ROM_NAME:.gba=.elf)
MODERN_MAP_NAME := $(MODERN_ROM_NAME:.gba=.map)
MODERN_OBJ_DIR_NAME := $(OBJ_BASE_DIR_NAME)/modern_$(BUILD_CONFIG)

SHELL := /bin/bash -o pipefail

ELF = $(ROM:.gba=.elf)
MAP = $(ROM:.gba=.map)
SYM = $(ROM:.gba=.sym)

ifeq ($(MODERN),0)
TEST_OBJ_DIR_NAME := build/test
else
TEST_OBJ_DIR_NAME := build/modern_test$(if $(filter debug,$(BUILD_CONFIG)),_debug)
endif
TESTELF = $(ROM:.gba=-test.elf)
HEADLESSELF = $(ROM:.gba=-test-headless.elf)

C_SUBDIR = src
GFLIB_SUBDIR = gflib
ASM_SUBDIR = asm
DATA_SRC_SUBDIR = src/data
DATA_ASM_SUBDIR = data
SONG_SUBDIR = sound/songs
MID_SUBDIR = sound/songs/midi
SAMPLE_SUBDIR = sound/direct_sound_samples
CRY_SUBDIR = sound/direct_sound_samples/cries
TEST_SUBDIR = test

C_BUILDDIR = $(OBJ_DIR)/$(C_SUBDIR)
GFLIB_BUILDDIR = $(OBJ_DIR)/$(GFLIB_SUBDIR)
ASM_BUILDDIR = $(OBJ_DIR)/$(ASM_SUBDIR)
DATA_ASM_BUILDDIR = $(OBJ_DIR)/$(DATA_ASM_SUBDIR)
SONG_BUILDDIR = $(OBJ_DIR)/$(SONG_SUBDIR)
MID_BUILDDIR = $(OBJ_DIR)/$(MID_SUBDIR)
TEST_BUILDDIR = $(OBJ_DIR)/$(TEST_SUBDIR)

ASFLAGS := -mcpu=arm7tdmi --defsym MODERN=$(MODERN)

ifeq ($(EXPANSION), 1)
ASFLAGS += --defsym ROGUE_EXPANSION=1
endif

ifeq ($(RELEASE), 1)
ASFLAGS += --defsym ROGUE_RELEASE=1
endif

ifeq ($(RELEASE), 0)
ASFLAGS += --defsym ROGUE_DEBUG=1
endif

ifeq ($(MODERN),0)
CC1             := tools/agbcc/bin/agbcc$(EXE)
override CFLAGS += -mthumb-interwork -Wimplicit -Wparentheses -Werror -O2 -fhex-asm -g
ROM := $(ROM_NAME)
OBJ_DIR := $(OBJ_DIR_NAME)
LIBPATH := -L ../../tools/agbcc/lib
LIB := $(LIBPATH) -lgcc -lc -L../../libagbsyscall -lagbsyscall
else
CC1              = $(shell $(PATH_MODERNCC) --print-prog-name=cc1) -quiet
ifeq ($(TEST),1)
override CFLAGS += -O2
else ifeq ($(RELEASE),0)
override CFLAGS += -Og
else
override CFLAGS += -O2
endif
override CFLAGS += -mthumb -mthumb-interwork -mabi=apcs-gnu -mtune=arm7tdmi -march=armv4t -fno-toplevel-reorder -Wno-pointer-to-int-cast -std=gnu17 -Werror -Wall -Wno-strict-aliasing -Wno-attribute-alias -Woverride-init
ifeq ($(ANALYZE),1)
override CFLAGS += -fanalyzer
endif
# Only throw an error for unused elements if its RH-Hideout's repo
ifeq ($(UNUSED_ERROR),0)
#ifneq ($(GITHUB_REPOSITORY_OWNER),rh-hideout)
override CFLAGS += -Wno-error=unused-variable -Wno-error=unused-const-variable -Wno-error=unused-parameter -Wno-error=unused-function -Wno-error=unused-but-set-parameter -Wno-error=unused-but-set-variable -Wno-error=unused-value -Wno-error=unused-local-typedefs
#endif
endif
ROM := $(MODERN_ROM_NAME)
OBJ_DIR := $(MODERN_OBJ_DIR_NAME)
LIBPATH := -L "$(dir $(shell $(PATH_MODERNCC) -mthumb -print-file-name=libgcc.a))" -L "$(dir $(shell $(PATH_MODERNCC) -mthumb -print-file-name=libnosys.a))" -L "$(dir $(shell $(PATH_MODERNCC) -mthumb -print-file-name=libc.a))"
LIB := $(LIBPATH) -lc -lnosys -lgcc -L../../libagbsyscall -lagbsyscall
endif

ifeq ($(TESTELF),$(MAKECMDGOALS))
  TEST := 1
endif

ifeq ($(TEST),1)
OBJ_DIR := $(TEST_OBJ_DIR_NAME)
endif

CPPFLAGS := -iquote include -iquote $(GFLIB_SUBDIR) -Wno-trigraphs -DMODERN=$(MODERN) -DTESTING=$(TEST)
ifneq ($(MODERN),1)
CPPFLAGS += -I tools/agbcc/include -I tools/agbcc -nostdinc -undef
endif

ifeq ($(EXPANSION), 1)
CPPFLAGS += -D ROGUE_EXPANSION=1
endif

ifeq ($(RELEASE), 1)
CPPFLAGS += -D ROGUE_RELEASE=1
endif

ifeq ($(RELEASE), 0)
CPPFLAGS += -D ROGUE_DEBUG=1
endif



SHA1 := $(shell { command -v sha1sum || command -v shasum; } 2>/dev/null) -c
GFX := tools/gbagfx/gbagfx$(EXE)
AIF := tools/aif2pcm/aif2pcm$(EXE)
MID := tools/mid2agb/mid2agb$(EXE)
SCANINC := tools/scaninc/scaninc$(EXE)
PREPROC := tools/preproc/preproc$(EXE)
RAMSCRGEN := tools/ramscrgen/ramscrgen$(EXE)
FIX := tools/gbafix/gbafix$(EXE)
MAPJSON := tools/mapjson/mapjson$(EXE)
JSONPROC := tools/jsonproc/jsonproc$(EXE)
PATCHELF := tools/patchelf/patchelf$(EXE)
ROMTEST ?= $(shell { command -v mgba-rom-test || command -v tools/mgba/mgba-rom-test$(EXE); } 2>/dev/null)
ROMTESTHYDRA := tools/mgba-rom-test-hydra/mgba-rom-test-hydra$(EXE)
MEMORYSTATS := tools/Pokabbie/Build/MemoryStats/memorystats$(EXE)
CUSTOMJSON := tools/Pokabbie/Build/CustomJson/customjson$(EXE)

PERL := perl

# Inclusive list. If you don't want a tool to be built, don't add it here.
TOOLDIRS := tools/aif2pcm tools/bin2c tools/gbafix tools/gbagfx tools/jsonproc tools/mapjson tools/mid2agb tools/preproc tools/ramscrgen tools/rsfont tools/scaninc
CHECKTOOLDIRS = tools/patchelf tools/mgba-rom-test-hydra
TOOLBASE = $(TOOLDIRS:tools/%=%)
TOOLS = $(foreach tool,$(TOOLBASE),tools/$(tool)/$(tool)$(EXE))

MAKEFLAGS += --no-print-directory

# Clear the default suffixes
.SUFFIXES:
# Don't delete intermediate files
.SECONDARY:
# Delete files that weren't built properly
.DELETE_ON_ERROR:

# Secondary expansion is required for dependency variables in object rules.
.SECONDEXPANSION:

.PHONY: all rom clean compare tidy tools check-tools mostlyclean clean-tools clean-check-tools $(TOOLDIRS) $(CHECKTOOLDIRS) libagbsyscall agbcc modern tidymodern tidynonmodern check

infoshell = $(foreach line, $(shell $1 | sed "s/ /__SPACE__/g"), $(info $(subst __SPACE__, ,$(line))))

# Build tools when building the rom
# Disable dependency scanning for clean/tidy/tools
# Use a separate minimal makefile for speed
# Since we don't need to reload most of this makefile
ifeq (,$(filter-out all rom compare agbcc modern check libagbsyscall syms $(TESTELF),$(MAKECMDGOALS)))
$(call infoshell, $(MAKE) -f make_tools.mk)
else
NODEP ?= 1
endif

# check if we need to scan dependencies based on the rule
ifeq (,$(MAKECMDGOALS))
  SCAN_DEPS ?= 1
else
  # clean, tidy, tools, check-tools, mostlyclean, clean-tools, clean-check-tools, $(TOOLDIRS), $(CHECKTOOLDIRS), tidymodern, tidynonmodern, tidycheck don't even build the ROM
  # libagbsyscall does its own thing
  ifeq (,$(filter-out clean tidy tools mostlyclean clean-tools $(TOOLDIRS) clean-check-tools $(CHECKTOOLDIRS) tidymodern tidynonmodern tidycheck libagbsyscall,$(MAKECMDGOALS)))
    SCAN_DEPS ?= 0
  else
    SCAN_DEPS ?= 1
  endif
endif

ifeq ($(SCAN_DEPS),1)
# ZIP overlays cannot remove old sources. Exclude retired units even when  BUILD_WORKFLOW RETIRED_SYSTEMS
# invoking make directly. Only the explicit cleanup tool removes files.
RETIRED_FILES := $(shell awk '/^[a-z]/ {print $$1}' tools/retired_files.txt)
C_SRCS_IN := $(filter-out $(RETIRED_FILES),$(wildcard $(C_SUBDIR)/*.c $(C_SUBDIR)/*/*.c $(C_SUBDIR)/*/*/*.c))
C_SRCS := $(foreach src,$(C_SRCS_IN),$(if $(findstring .inc.c,$(src)),,$(src)))
C_OBJS := $(patsubst $(C_SUBDIR)/%.c,$(C_BUILDDIR)/%.o,$(C_SRCS))

TEST_SRCS_IN := $(wildcard $(TEST_SUBDIR)/*.c $(TEST_SUBDIR)/*/*.c $(TEST_SUBDIR)/*/*/*.c)
TEST_SRCS := $(foreach src,$(TEST_SRCS_IN),$(if $(findstring .inc.c,$(src)),,$(src)))
TEST_OBJS := $(patsubst $(TEST_SUBDIR)/%.c,$(TEST_BUILDDIR)/%.o,$(TEST_SRCS))
TEST_OBJS_REL := $(patsubst $(OBJ_DIR)/%,%,$(TEST_OBJS))

GFLIB_SRCS := $(wildcard $(GFLIB_SUBDIR)/*.c)
GFLIB_OBJS := $(patsubst $(GFLIB_SUBDIR)/%.c,$(GFLIB_BUILDDIR)/%.o,$(GFLIB_SRCS))

C_ASM_SRCS += $(wildcard $(C_SUBDIR)/*.s $(C_SUBDIR)/*/*.s $(C_SUBDIR)/*/*/*.s)
C_ASM_OBJS := $(patsubst $(C_SUBDIR)/%.s,$(C_BUILDDIR)/%.o,$(C_ASM_SRCS))

ASM_SRCS := $(wildcard $(ASM_SUBDIR)/*.s)
ASM_OBJS := $(patsubst $(ASM_SUBDIR)/%.s,$(ASM_BUILDDIR)/%.o,$(ASM_SRCS))

# get all the data/*.s files EXCEPT the ones with specific rules
REGULAR_DATA_ASM_SRCS := $(filter-out $(RETIRED_FILES) $(DATA_ASM_SUBDIR)/maps.s $(DATA_ASM_SUBDIR)/map_events.s, $(wildcard $(DATA_ASM_SUBDIR)/*.s))

DATA_ASM_SRCS := $(filter-out $(RETIRED_FILES),$(wildcard $(DATA_ASM_SUBDIR)/*.s))
DATA_ASM_OBJS := $(patsubst $(DATA_ASM_SUBDIR)/%.s,$(DATA_ASM_BUILDDIR)/%.o,$(DATA_ASM_SRCS))

SONG_SRCS := $(wildcard $(SONG_SUBDIR)/*.s)
SONG_OBJS := $(patsubst $(SONG_SUBDIR)/%.s,$(SONG_BUILDDIR)/%.o,$(SONG_SRCS))

MID_SRCS := $(filter-out $(RETIRED_FILES),$(wildcard $(MID_SUBDIR)/*.mid))
MID_OBJS := $(patsubst $(MID_SUBDIR)/%.mid,$(MID_BUILDDIR)/%.o,$(MID_SRCS))

OBJS     := $(C_OBJS) $(GFLIB_OBJS) $(C_ASM_OBJS) $(ASM_OBJS) $(DATA_ASM_OBJS) $(SONG_OBJS) $(MID_OBJS)
OBJS_REL := $(patsubst $(OBJ_DIR)/%,%,$(OBJS))

SUBDIRS  := $(sort $(dir $(OBJS) $(dir $(TEST_OBJS))))
$(shell mkdir -p $(SUBDIRS))
endif

AUTO_GEN_TARGETS :=

all: rom

tools: $(TOOLDIRS)

check-tools: $(CHECKTOOLDIRS)

syms: $(SYM)

$(TOOLDIRS):
	@$(MAKE) -C $@

$(CHECKTOOLDIRS):
	@$(MAKE) -C $@

rom: $(ROM)
ifeq ($(COMPARE),1)
	@$(SHA1) rom.sha1
endif

# For contributors to make sure a change didn't affect the contents of the ROM.
compare: all

clean: mostlyclean clean-tools clean-check-tools

clean-tools:
	@$(foreach tooldir,$(TOOLDIRS),$(MAKE) clean -C $(tooldir);)

clean-check-tools:
	@$(foreach tooldir,$(CHECKTOOLDIRS),$(MAKE) clean -C $(tooldir);)

mostlyclean: tidynonmodern tidymodern tidycheck
	rm -f $(IDLE_DATA:.lz=)
	find sound -iname '*.bin' -exec rm {} +
	rm -f $(MID_SUBDIR)/*.s
	find . \( -iname '*.1bpp' -o -iname '*.4bpp' -o -iname '*.8bpp' -o -iname '*.gbapal' -o -iname '*.lz' -o -iname '*.rl' -o -iname '*.latfont' -o -iname '*.hwjpnfont' -o -iname '*.fwjpnfont' \) -exec rm {} +
	rm -f $(DATA_ASM_SUBDIR)/layouts/layouts.inc $(DATA_ASM_SUBDIR)/layouts/layouts_table.inc
	rm -f $(DATA_ASM_SUBDIR)/maps/connections.inc $(DATA_ASM_SUBDIR)/maps/events.inc $(DATA_ASM_SUBDIR)/maps/groups.inc $(DATA_ASM_SUBDIR)/maps/headers.inc
	find $(DATA_ASM_SUBDIR)/maps \( -iname 'connections.inc' -o -iname 'events.inc' -o -iname 'header.inc' \) -exec rm {} +
	rm -f $(AUTO_GEN_TARGETS)
	rm -f $(patsubst %.pory,%.inc,$(shell find data/ -type f -name '*.pory'))
	@$(MAKE) clean -C libagbsyscall

tidy: tidynonmodern tidymodern tidycheck

tidynonmodern:
	rm -f $(ROM_NAME) $(ELF_NAME) $(MAP_NAME)
	rm -rf $(OBJ_BASE_DIR_NAME)/emerald_*

tidymodern:
	rm -f $(MODERN_ROM_NAME) $(MODERN_ELF_NAME) $(MODERN_MAP_NAME)
	rm -rf $(OBJ_BASE_DIR_NAME)/modern_*

tidycheck:
	rm -f $(TESTELF) $(HEADLESSELF)
	rm -rf $(TEST_OBJ_DIR_NAME)

ifneq ($(MODERN),0)
endif

include $(ROGUEPORYSCRIPTSDIR)/rogue_poryscripts.mk
include graphics_file_rules.mk
include map_data_rules.mk
include spritesheet_rules.mk
include json_data_rules.mk
include songs.mk
include $(DATA_SRC_SUBDIR)/rogue/custom_json_rules.mk

# Additional poses are only decoded in four-frame buffers.
# Use only the poses present for each view. Some imports are one-sided.
IDLE_PNG := $(foreach view,front back frontf backf,\
    $(wildcard graphics/pokemon/*/idle_$(view).png graphics/pokemon/*/*/idle_$(view).png graphics/pokemon/*/*/*/idle_$(view).png))
# All Unown forms use the same runtime float, even on older checkouts.
IDLE_PNG := $(filter-out graphics/pokemon/unown/%,$(IDLE_PNG))
IDLE_DATA := $(IDLE_PNG:.png=.delta.lz)
# Kleen | A form in a subdirectory can also have its own idle-only final pose.
IDLE_FINISH := $(patsubst %.png,%.4bpp,$(wildcard graphics/pokemon/*/idle_finish*.png graphics/pokemon/*/*/idle_finish*.png graphics/pokemon/*/*/*/idle_finish*.png))
IDLE_DIRS := $(sort $(dir $(IDLE_PNG)))
IDLE_PALETTE_DIRS := $(IDLE_DIRS) $(addprefix graphics/pokemon/deerling/,summer/ autumn/ winter/)
# Kleen | The delta must be packed against the exact entry art linked for
# this form. A single-picture front contributes three additional poses.
IDLE_ANIM_DIRS := $(dir $(wildcard $(addsuffix anim_front.png,$(IDLE_DIRS))))
IDLE_SINGLE_DIRS := $(filter-out $(IDLE_ANIM_DIRS),$(IDLE_DIRS))
IDLE_BASE := $(addsuffix anim_front.4bpp.lz,$(IDLE_ANIM_DIRS)) $(addsuffix front.4bpp.lz,$(IDLE_SINGLE_DIRS)) $(addsuffix back.4bpp.lz,$(IDLE_DIRS))
IDLE_BASE += $(addsuffix normal.gbapal.lz,$(IDLE_PALETTE_DIRS)) $(addsuffix shiny.gbapal.lz,$(IDLE_PALETTE_DIRS))
IDLE_BASE += $(patsubst %.png,%.4bpp.lz,$(wildcard $(addsuffix anim_frontf.png,$(IDLE_DIRS)) $(addsuffix backf.png,$(IDLE_DIRS))))
IDLE_BASE += $(patsubst %.pal,%.gbapal.lz,$(wildcard $(addsuffix normalf.pal,$(IDLE_DIRS)) $(addsuffix shinyf.pal,$(IDLE_DIRS))))
$(C_BUILDDIR)/pokemon.o: $(wildcard src/data/pokemon/species_info/gen_*.h) src/data/graphics/pokemon.h include/mon_idle.h
.PHONY: idle-data
idle-data: $(IDLE_DATA) $(IDLE_BASE) $(IDLE_FINISH)
# Kleen | Species records now reference their idle extensions directly.  BUILD_WORKFLOW IDLE_PLAYBACK IDLE_ASSETS
$(C_BUILDDIR)/pokemon.o: $(IDLE_BASE) $(IDLE_DATA) $(IDLE_FINISH) src/data/mon_idle.h
$(C_BUILDDIR)/battle_gfx_sfx_util.o: include/battle.h
$(C_BUILDDIR)/battle_main.o: include/battle.h
$(C_BUILDDIR)/battle_gfx_sfx_util.o $(C_BUILDDIR)/pokemon_summary_screen.o $(C_BUILDDIR)/pokemon_debug.o $(C_BUILDDIR)/script_menu.o: include/mon_idle.h
$(TEST_BUILDDIR)/battler_idle.o: $(IDLE_DATA:.delta.lz=.4bpp) include/battle.h

%/idle_front.delta: %/anim_front.4bpp %/idle_front.4bpp tools/pack_battler_idle.py
	python3 tools/pack_battler_idle.py $< $(word 2,$^) $@
$(filter $(addsuffix idle_front.delta,$(IDLE_SINGLE_DIRS)),$(IDLE_DATA:.lz=)): %/idle_front.delta: %/front.4bpp %/idle_front.4bpp tools/pack_battler_idle.py
	python3 tools/pack_battler_idle.py $< $(word 2,$^) $@
%/idle_frontf.delta: %/anim_frontf.4bpp %/idle_frontf.4bpp tools/pack_battler_idle.py
	python3 tools/pack_battler_idle.py $< $(word 2,$^) $@
%/idle_back.delta: %/back.4bpp %/idle_back.4bpp tools/pack_battler_idle.py
	python3 tools/pack_battler_idle.py $< $(word 2,$^) $@
%/idle_backf.delta: %/backf.4bpp %/idle_backf.4bpp tools/pack_battler_idle.py
	python3 tools/pack_battler_idle.py $< $(word 2,$^) $@

# Trainer IDs live in the run save. Keep debug-only entries at the end of  BUILD_WORKFLOW TRAINER_ID_STABILITY
# trainers.json and rebuild the table even for incremental NODEP builds.
# The generator emits included files before local groups. Moving the old
# local misc_trainers group to misc.json keeps those IDs in place and lets
# debug.json append both helpers last. Never patch the generated IDs by hand.
$(C_BUILDDIR)/data.o: $(DATA_SRC_SUBDIR)/rogue/trainers.h $(DATA_SRC_SUBDIR)/rogue/trainers.json
# Rebuild the public version and credits on incremental NODEP builds.  BUILD_WORKFLOW TITLE_AND_CREDITS
$(C_BUILDDIR)/data.o: src/data/rogue_strings.h
$(C_BUILDDIR)/credits.o: src/data/credits.h
# Rebuild species innates on NODEP builds when the table changes.  BUILD_WORKFLOW INNATE_ASSIGNMENTS
$(C_BUILDDIR)/pokemon.o: src/data/rogue/species_innates.h
# Kleen | Build the single-ability Summary tilemap even with NODEP=1.
$(C_BUILDDIR)/pokemon_summary_screen.o: graphics/summary_screen/page_info_single.bin.lz
# Kleen | Rebuild saddle positions when applying ride data on a NODEP build.
$(C_BUILDDIR)/rogue_ridemon.o: src/data/rogue_ridemon_infos.h
# The Unique tracker now opens its portrait together with the details.  BUILD_WORKFLOW UNIQUE_PC_MENU
$(DATA_ASM_BUILDDIR)/event_scripts.o: data/maps/Rogue_Interior_BillsLab/scripts.inc
# Kleen | Reassemble the Potion Cauldron script on incremental NODEP builds.
$(DATA_ASM_BUILDDIR)/event_scripts.o: data/maps/Rogue_Area_FarmingField/scripts.inc
# Kleen | Rebuild the narrow font when installing shop sparkles on NODEP builds.
$(C_BUILDDIR)/fonts.o: graphics/fonts/narrow.latfont
# Kleen | Include the Max Mushroom description in incremental builds.
$(DATA_ASM_BUILDDIR)/event_scripts.o: $(ROGUEPORYSCRIPTSDIR)/Strings/Rogue_Strings_Items.inc
# Kleen | Reassemble Cut and Rock Smash on incremental NODEP builds.
$(DATA_ASM_BUILDDIR)/event_scripts.o: data/scripts/field_move_scripts.inc

# Kleen | Rebuild encounter data and graphics when applying an update with NODEP.
KLEEN_ENCOUNTERS := Rogue_Encounter_BattleTower Rogue_Encounter_ChargeStoneCave Rogue_Encounter_DragonSpiralTower Rogue_Encounter_PokeBallFactory Rogue_Encounter_LysandreLabs
KLEEN_TEAM_PICS := $(basename $(wildcard graphics/trainers/front_pics/team/plasma_*.png graphics/trainers/front_pics/team/flare_*.png))
KLEEN_TEAM_OW := $(basename $(wildcard graphics/object_events/pics/rogue/npc/team/plasma_grunt*.png graphics/object_events/pics/rogue/npc/team/flare_grunt*.png))
KLEEN_TILESETS := $(addprefix data/tilesets/secondary/,battle_frontier cave_alt facility_galactic pacifidlog)
$(C_BUILDDIR)/tilesets.o: data/tilesets/secondary/battle_frontier/tiles.4bpp.lz $(addsuffix /metatiles.bin,$(KLEEN_TILESETS)) $(addsuffix /metatile_attributes.bin,$(KLEEN_TILESETS))
$(DATA_ASM_BUILDDIR)/maps.o: $(addprefix data/layouts/,$(addsuffix /map.bin,$(KLEEN_ENCOUNTERS)))
$(DATA_ASM_BUILDDIR)/event_scripts.o: $(addprefix data/maps/,$(addsuffix /scripts.inc,$(KLEEN_ENCOUNTERS))) $(ROGUEPORYSCRIPTSDIR)/Generated/trainers.inc data/specials.inc
$(C_BUILDDIR)/graphics.o: src/data/graphics/trainers.h $(addsuffix .4bpp.lz,$(KLEEN_TEAM_PICS)) $(addsuffix .gbapal.lz,$(KLEEN_TEAM_PICS))
$(C_BUILDDIR)/event_object_movement.o: src/data/object_events/object_event_graphics_info.h src/data/object_events/object_event_pic_tables.h $(addsuffix .4bpp,$(KLEEN_TEAM_OW))
$(C_BUILDDIR)/data.o: src/data/rogue/battle_music.h src/data/rogue_routes.h src/data/rogue_bake_data.h src/data/rogue_pokedex.h src/data/rogue_pokemon_profiles/gen_9.h include/constants/map_groups.h
$(C_BUILDDIR)/rogue_gifts.o: src/data/rogue/custom_mons.h include/constants/generated/custom_mons.h
$(C_BUILDDIR)/rogue_quest.o: include/constants/generated/custom_mons.h
$(C_BUILDDIR)/rogue_adventurepaths.o $(C_BUILDDIR)/debug.o: include/constants/map_groups.h include/constants/layouts.h
$(C_BUILDDIR)/field_specials.o $(C_BUILDDIR)/rogue_pokedex.o $(C_BUILDDIR)/rogue_baked.o: include/constants/rogue_pokedex.h
$(C_BUILDDIR)/pokemon.o: src/data/battle_moves.h
$(C_BUILDDIR)/item.o: src/data/rogue_items.h
$(C_BUILDDIR)/rogue_battlechecker.o: graphics/rogue_battlechecker/checker.gbapal graphics/rogue_battlechecker/checker.4bpp.lz graphics/rogue_battlechecker/checker.bin.lz
# A change to the preview coordinates or cancellation API must also
# invalidate cached viewer objects when automatic dependencies are off.
$(C_BUILDDIR)/pokemon_debug.o: include/pokemon_debug.h
$(C_BUILDDIR)/pokemon_debug.o: include/constants/pokemon_debug.h include/pokemon_animation.h
$(C_BUILDDIR)/pokemon_animation.o: include/pokemon_animation.h

# RELEASE selects both native and custom debug tools. Keep these explicit
# dependencies for NODEP builds and for overlays on the old development build.
DEV_OBJECTS := debug field_control_avatar pokemon_summary_screen rogue_settings_ui battle_controller_player development development_anim option_menu start_menu reshow_battle_screen battle_util
$(addprefix $(C_BUILDDIR)/,$(addsuffix .o,$(DEV_OBJECTS))) $(TEST_BUILDDIR)/development.o: include/config/development.h include/development.h
include $(OBJEVENTGFXDIR)/pokemon_ow/include/spritesheet_rules_gen.mk

# Kleen | Reuse the generated sheet list, sizes and palette paths. Each
# build configuration owns its packed data, including NODEP builds.
OW_MON_DIR := $(OBJEVENTGFXDIR)/pokemon_ow/include
OW_MON_MANIFEST := $(OW_MON_DIR)/object_event_graphics_gen.h
OW_MON_TABLES := $(OW_MON_DIR)/object_event_graphics_info_gen.h
OW_MON_HEADER := $(OBJ_DIR)/packed_overworld_mons.h
OW_MON_ASSETS := $(shell sed -n 's/.*INCBIN_U[0-9]*("\([^"]*\)").*/\1/p' $(OW_MON_MANIFEST))
$(OW_MON_HEADER): tools/pack_overworld_mons.py $(OW_MON_MANIFEST) $(OW_MON_TABLES) $(filter %.4bpp,$(OW_MON_ASSETS))
	python3 $< $(OW_MON_DIR) $@
$(C_BUILDDIR)/event_object_movement.o: private CPPFLAGS += -I$(OBJ_DIR) -DPACKED_OW_MONS
$(C_BUILDDIR)/event_object_movement.o: $(OW_MON_HEADER) $(filter %.gbapal,$(OW_MON_ASSETS))
$(GFLIB_BUILDDIR)/sprite.o $(C_BUILDDIR)/overworld.o: include/packed_overworld.h


%.s: ;
%.png: ;
%.pal: ;
%.aif: ;
%.pory: ;

%.1bpp: %.png  ; $(GFX) $< $@
%.4bpp: %.png  ; $(GFX) $< $@
%.8bpp: %.png  ; $(GFX) $< $@
%.gbapal: %.pal ; $(GFX) $< $@
%.gbapal: %.png ; $(GFX) $< $@
%.lz: % ; $(GFX) $< $@
%.rl: % ; $(GFX) $< $@

$(CRY_SUBDIR)/uncomp_%.bin: $(CRY_SUBDIR)/uncomp_%.aif ; $(AIF) $< $@
$(CRY_SUBDIR)/%.bin: $(CRY_SUBDIR)/%.aif ; $(AIF) $< $@ --compress
sound/%.bin: sound/%.aif ; $(AIF) $< $@
data/%.inc: data/%.pory; $(PORYSCRIPT) -i $< -o $@ $(PORYSCRIPTARGS)


ifeq ($(MODERN),0)
$(C_BUILDDIR)/libc.o: CC1 := tools/agbcc/bin/old_agbcc$(EXE)
$(C_BUILDDIR)/libc.o: CFLAGS := -O2

$(C_BUILDDIR)/siirtc.o: CFLAGS := -mthumb-interwork

$(C_BUILDDIR)/agb_flash.o: CFLAGS := -O -mthumb-interwork
$(C_BUILDDIR)/agb_flash_1m.o: CFLAGS := -O -mthumb-interwork
$(C_BUILDDIR)/agb_flash_mx.o: CFLAGS := -O -mthumb-interwork

$(C_BUILDDIR)/m4a.o: CC1 := tools/agbcc/bin/old_agbcc$(EXE)

$(C_BUILDDIR)/record_mixing.o: CFLAGS += -ffreestanding
$(C_BUILDDIR)/librfu_intr.o: CC1 := tools/agbcc/bin/agbcc_arm$(EXE)
$(C_BUILDDIR)/librfu_intr.o: CFLAGS := -O2 -mthumb-interwork -quiet
else
$(C_BUILDDIR)/librfu_intr.o: CFLAGS := -mthumb-interwork -O2 -mabi=apcs-gnu -mtune=arm7tdmi -march=armv4t -fno-toplevel-reorder -Wno-pointer-to-int-cast
endif

#ifeq ($(DINFO),1)
override CFLAGS += -g
#endif

# The dep rules have to be explicit or else missing files won't be reported.
# As a side effect, they're evaluated immediately instead of when the rule is invoked.
# It doesn't look like $(shell) can be deferred so there might not be a better way.

ifeq ($(SCAN_DEPS),1)
ifeq ($(NODEP),1)
$(C_BUILDDIR)/%.o: $(C_SUBDIR)/%.c
ifeq (,$(KEEP_TEMPS))
	@echo "$(CC1) <flags> -o $@ $<"
	@$(CPP) $(CPPFLAGS) $< | $(PREPROC) $< charmap.txt -i | $(CC1) $(CFLAGS) -o - - | cat - <(echo -e ".text\n\t.align\t2, 0") | $(AS) $(ASFLAGS) -o $@ -
else
	@$(CPP) $(CPPFLAGS) $< -o $(C_BUILDDIR)/$*.i
	@$(PREPROC) $(C_BUILDDIR)/$*.i charmap.txt | $(CC1) $(CFLAGS) -o $(C_BUILDDIR)/$*.s
	@echo -e ".text\n\t.align\t2, 0\n" >> $(C_BUILDDIR)/$*.s
	$(AS) $(ASFLAGS) -o $@ $(C_BUILDDIR)/$*.s
endif
else
define C_DEP
$1: $2 $$(shell $(SCANINC) -I include -I tools/agbcc/include -I gflib $2)
ifeq (,$$(KEEP_TEMPS))
	@echo "$$(CC1) <flags> -o $$@ $$<"
	@$$(CPP) $$(CPPFLAGS) $$< | $$(PREPROC) $$< charmap.txt -i | $$(CC1) $$(CFLAGS) -o - - | cat - <(echo -e ".text\n\t.align\t2, 0") | $$(AS) $$(ASFLAGS) -o $$@ -
else
	@$$(CPP) $$(CPPFLAGS) $$< -o $$(C_BUILDDIR)/$3.i
	@$$(PREPROC) $$(C_BUILDDIR)/$3.i charmap.txt | $$(CC1) $$(CFLAGS) -o $$(C_BUILDDIR)/$3.s
	@echo -e ".text\n\t.align\t2, 0\n" >> $$(C_BUILDDIR)/$3.s
	$$(AS) $$(ASFLAGS) -o $$@ $$(C_BUILDDIR)/$3.s
endif
endef
$(foreach src, $(C_SRCS), $(eval $(call C_DEP,$(patsubst $(C_SUBDIR)/%.c,$(C_BUILDDIR)/%.o,$(src)),$(src),$(patsubst $(C_SUBDIR)/%.c,%,$(src)))))
endif

ifeq ($(NODEP),1)
$(GFLIB_BUILDDIR)/%.o: $(GFLIB_SUBDIR)/%.c $$(c_dep)
ifeq (,$(KEEP_TEMPS))
	@echo "$(CC1) <flags> -o $@ $<"
	@$(CPP) $(CPPFLAGS) $< | $(PREPROC) $< charmap.txt -i | $(CC1) $(CFLAGS) -o - - | cat - <(echo -e ".text\n\t.align\t2, 0") | $(AS) $(ASFLAGS) -o $@ -
else
	@$(CPP) $(CPPFLAGS) $< -o $(GFLIB_BUILDDIR)/$*.i
	@$(PREPROC) $(GFLIB_BUILDDIR)/$*.i charmap.txt | $(CC1) $(CFLAGS) -o $(GFLIB_BUILDDIR)/$*.s
	@echo -e ".text\n\t.align\t2, 0\n" >> $(GFLIB_BUILDDIR)/$*.s
	$(AS) $(ASFLAGS) -o $@ $(GFLIB_BUILDDIR)/$*.s
endif
else
define GFLIB_DEP
$1: $2 $$(shell $(SCANINC) -I include -I tools/agbcc/include -I gflib $2)
ifeq (,$$(KEEP_TEMPS))
	@echo "$$(CC1) <flags> -o $$@ $$<"
	@$$(CPP) $$(CPPFLAGS) $$< | $$(PREPROC) $$< charmap.txt -i | $$(CC1) $$(CFLAGS) -o - - | cat - <(echo -e ".text\n\t.align\t2, 0") | $$(AS) $$(ASFLAGS) -o $$@ -
else
	@$$(CPP) $$(CPPFLAGS) $$< -o $$(GFLIB_BUILDDIR)/$3.i
	@$$(PREPROC) $$(GFLIB_BUILDDIR)/$3.i charmap.txt | $$(CC1) $$(CFLAGS) -o $$(GFLIB_BUILDDIR)/$3.s
	@echo -e ".text\n\t.align\t2, 0\n" >> $$(GFLIB_BUILDDIR)/$3.s
	$$(AS) $$(ASFLAGS) -o $$@ $$(GFLIB_BUILDDIR)/$3.s
endif
endef
$(foreach src, $(GFLIB_SRCS), $(eval $(call GFLIB_DEP,$(patsubst $(GFLIB_SUBDIR)/%.c,$(GFLIB_BUILDDIR)/%.o, $(src)),$(src),$(patsubst $(GFLIB_SUBDIR)/%.c,%, $(src)))))
endif

# Kleen | Camera steps, walkers and sprite drawing share one frame budget.
# Use the release optimizer for these hot loops in playable Debug too. Keep
# all debug defines, checks and symbols. Tests and Release already use -O2.
ifeq ($(MODERN)-$(RELEASE)-$(TEST),1-0-0)
FIELD_FRAME_OBJS := $(GFLIB_BUILDDIR)/sprite.o $(addprefix $(C_BUILDDIR)/, \
    field_camera.o fieldmap.o event_object_movement.o overworld.o \
    field_effect.o field_effect_helpers.o field_control_avatar.o field_player_avatar.o \
    metatile_behavior.o rogue_followmon.o rogue_ridemon.o wild_encounter.o)
$(FIELD_FRAME_OBJS): private override CFLAGS += -O2
$(FIELD_FRAME_OBJS): Makefile
endif

ifeq ($(NODEP),1)
$(C_BUILDDIR)/%.o: $(C_SUBDIR)/%.s
	$(PREPROC) $< charmap.txt | $(CPP) -I include - | $(AS) $(ASFLAGS) -o $@
else
define SRC_ASM_DATA_DEP
$1: $2 $$(shell $(SCANINC) -I include -I "" $2)
	$$(PREPROC) $$< charmap.txt | $$(CPP) -I include - | $$(AS) $$(ASFLAGS) -o $$@
endef
$(foreach src, $(C_ASM_SRCS), $(eval $(call SRC_ASM_DATA_DEP,$(patsubst $(C_SUBDIR)/%.s,$(C_BUILDDIR)/%.o, $(src)),$(src))))
endif

ifeq ($(NODEP),1)
$(ASM_BUILDDIR)/%.o: $(ASM_SUBDIR)/%.s
	$(AS) $(ASFLAGS) -o $@ $<
else
define ASM_DEP
$1: $2 $$(shell $(SCANINC) -I include -I "" $2)
	$$(AS) $$(ASFLAGS) -o $$@ $$<
endef
$(foreach src, $(ASM_SRCS), $(eval $(call ASM_DEP,$(patsubst $(ASM_SUBDIR)/%.s,$(ASM_BUILDDIR)/%.o, $(src)),$(src))))
endif

ifeq ($(NODEP),1)
$(DATA_ASM_BUILDDIR)/%.o: $(DATA_ASM_SUBDIR)/%.s
	$(PREPROC) $< charmap.txt | $(CPP) -I include - | $(AS) $(ASFLAGS) -o $@
else
$(foreach src, $(REGULAR_DATA_ASM_SRCS), $(eval $(call SRC_ASM_DATA_DEP,$(patsubst $(DATA_ASM_SUBDIR)/%.s,$(DATA_ASM_BUILDDIR)/%.o, $(src)),$(src))))
endif
endif

$(SONG_BUILDDIR)/%.o: $(SONG_SUBDIR)/%.s
	$(AS) $(ASFLAGS) -I sound -o $@ $<

$(OBJ_DIR)/sym_bss.ld: sym_bss.txt
	$(RAMSCRGEN) .bss $< ENGLISH > $@

$(OBJ_DIR)/sym_common.ld: sym_common.txt $(C_OBJS) $(wildcard common_syms/*.txt)
	$(RAMSCRGEN) COMMON $< ENGLISH -c $(C_BUILDDIR),common_syms > $@

$(OBJ_DIR)/sym_ewram.ld: sym_ewram.txt
	$(RAMSCRGEN) ewram_data $< ENGLISH > $@

# NOTE: Based on C_DEP above, but without NODEP and KEEP_TEMPS handling.
define TEST_DEP
$1: $2 $$(shell $(SCANINC) -I include -I tools/agbcc/include -I gflib $2)
	@echo "$$(CC1) <flags> -o $$@ $$<"
	@$$(CPP) $$(CPPFLAGS) $$< | $$(PREPROC) $$< charmap.txt -i | $$(CC1) $$(CFLAGS) -o - - | cat - <(echo -e ".text\n\t.align\t2, 0") | $$(AS) $$(ASFLAGS) -o $$@ -
endef
# Kleen | Fit the full suite below DACS at 0x09FFC000. Optimise only the
# test cases for size and keep the game and runner on their original flags.
# Rebuild existing test objects when installing this change over a cached build.
ifeq ($(MODERN),1)
COMPACT_TEST_OBJS := $(filter-out $(TEST_BUILDDIR)/test_runner%.o,$(TEST_OBJS))
$(COMPACT_TEST_OBJS): private override CFLAGS += -Os
$(COMPACT_TEST_OBJS): Makefile
endif
$(foreach src, $(TEST_SRCS), $(eval $(call TEST_DEP,$(patsubst $(TEST_SUBDIR)/%.c,$(TEST_BUILDDIR)/%.o,$(src)),$(src),$(patsubst $(TEST_SUBDIR)/%.c,%,$(src)))))

ifeq ($(MODERN),0)
LD_SCRIPT := ld_script.ld
LD_SCRIPT_DEPS := $(OBJ_DIR)/sym_bss.ld $(OBJ_DIR)/sym_common.ld $(OBJ_DIR)/sym_ewram.ld
else
LD_SCRIPT := ld_script_modern.ld
LD_SCRIPT_DEPS :=
endif

$(OBJ_DIR)/ld_script.ld: $(LD_SCRIPT) $(LD_SCRIPT_DEPS)
	cd $(OBJ_DIR) && sed "s#tools/#../../tools/#g" ../../$(LD_SCRIPT) > ld_script.ld

LDFLAGS = -Map ../../$(MAP)
$(ELF): $(OBJ_DIR)/ld_script.ld $(OBJS) libagbsyscall tools/retired_files.txt
	@echo "cd $(OBJ_DIR) && $(LD) $(LDFLAGS) -T ld_script.ld -o ../../$@ <objects> <lib>"
	@cd $(OBJ_DIR) && $(LD) $(LDFLAGS) -T ld_script.ld --print-memory-usage -o ../../$@ $(OBJS_REL) $(LIB) | cat
	$(FIX) $@ -t"$(TITLE)" -c$(GAME_CODE) -m$(MAKER_CODE) -r$(REVISION) --silent

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@
	$(FIX) $@ -p --silent
	@echo "ROM size:" $$(stat -c "%s" $(ROM) | numfmt --to=iec --format="%.2f")
	@echo $(MEMORYSTATS) -F $(MODERN_MAP_NAME)

agbcc: all

modern: all

LD_SCRIPT_TEST := ld_script_test.ld
PARTIAL_TEST_OBJ := test/partial_test_objs.o

# Work around command-line length limit
# On Msys2 the max command line is 32 000 characters.  --via option?
$(OBJ_DIR)/$(PARTIAL_TEST_OBJ): $(TEST_OBJS)
	@echo "$(LD) -r -o $(OBJ_DIR)/$(PARTIAL_TEST_OBJ) <test objects>"
	@$(LD) -r -o $(OBJ_DIR)/$(PARTIAL_TEST_OBJ) $(TEST_OBJS)

$(OBJ_DIR)/ld_script_test.ld: $(LD_SCRIPT_TEST) $(LD_SCRIPT_DEPS)
	cd $(OBJ_DIR) && sed "s#tools/#../../tools/#g" ../../$(LD_SCRIPT_TEST) > ld_script_test.ld

$(TESTELF): $(OBJ_DIR)/ld_script_test.ld $(OBJS) $(OBJ_DIR)/$(PARTIAL_TEST_OBJ) libagbsyscall tools check-tools
	@echo "cd $(OBJ_DIR) && $(LD) -T ld_script_test.ld -o ../../$@ <objects> $(PARTIAL_TEST_OBJ) <lib>"
	@cd $(OBJ_DIR) && $(LD) $(TESTLDFLAGS) -T ld_script_test.ld -o ../../$@ $(OBJS_REL) $(PARTIAL_TEST_OBJ) $(LIB)
	$(FIX) $@ -t"$(TITLE)" -c$(GAME_CODE) -m$(MAKER_CODE) -r$(REVISION) -d0 --silent
	$(PATCHELF) $(TESTELF) gTestRunnerArgv "$(TESTS)\0"

ifeq ($(GITHUB_REPOSITORY_OWNER),rh-hideout)
TEST_SKIP_IS_FAIL := \x01
else
TEST_SKIP_IS_FAIL := \x00
endif

check: $(TESTELF)
	@cp $< $(HEADLESSELF)
	$(PATCHELF) $(HEADLESSELF) gTestRunnerHeadless '\x01' gTestRunnerSkipIsFail "$(TEST_SKIP_IS_FAIL)"
	$(ROMTESTHYDRA) $(ROMTEST) $(OBJCOPY) $(HEADLESSELF)

libagbsyscall:
	@$(MAKE) -C libagbsyscall TOOLCHAIN=$(TOOLCHAIN) MODERN=$(MODERN)

###################
### Symbol file ###
###################

$(SYM): $(ELF)
	$(OBJDUMP) -t $< | sort -u | grep -E "^0[2389]" | $(PERL) -p -e 's/^(\w{8}) (\w).{6} \S+\t(\w{8}) (\S+)$$/\1 \2 \3 \4/g' > $@
