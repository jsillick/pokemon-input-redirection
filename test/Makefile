ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

export TARGET := ds_remote_test
export TOPDIR := $(CURDIR)
GAME_TITLE     := DS remote input test
GAME_SUBTITLE1 := Wi-Fi input receiver
GAME_SUBTITLE2 := Homebrew

include $(DEVKITARM)/ds_rules

.PHONY: all core arm7 arm9 clean

all: $(TARGET).cia

core:
	@$(MAKE) --no-print-directory -C ../core
	@mkdir -p arm9/data
	@cp -u ../core/bin/*.bin arm9/data/

arm7:
	@$(MAKE) --no-print-directory -C arm7

arm9: core
	@$(MAKE) --no-print-directory -C arm9

# DSi title type (homebrew) with access to the SCFG registers on the ARM7.
$(TARGET).nds: arm7 arm9
	@ndstool -c $@ -7 arm7/$(TARGET).elf -9 arm9/$(TARGET).elf -b $(GAME_ICON) \
		"$(GAME_TITLE);$(GAME_SUBTITLE1);$(GAME_SUBTITLE2)" -g KRMA 00 "DSREMOTETEST" -z 80040000 -u 00030004

$(TARGET).cia: $(TARGET).nds
	@python3 ../tools/make_cia.py $< $@

clean:
	@$(MAKE) --no-print-directory -C ../core clean
	@$(MAKE) --no-print-directory -C arm7 clean
	@$(MAKE) --no-print-directory -C arm9 clean
	@rm -rf arm9/data $(TARGET).nds $(TARGET).cia
