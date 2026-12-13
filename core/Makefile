ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/base_rules

# The WiFi code as flat binaries.
# ARM7 (DS games). The address can't be changed later.
#  3ds: Behind the ROM cache of nds-bootstrap (retail DS games) in the extra RAM that only the 3DS has.
#  dsi: In normal RAM. Only for the test program.
# ARM11 (GBA games). Works at any address. See remote_input_arm11.h
ADDR_3ds := 0x0DFCC000
ADDR_dsi := 0x02D00000

BUILD  := build
CFLAGS := -g -std=gnu11 -Wall -Wextra -Werror -O2 -ffreestanding -fno-tree-loop-distribute-patterns \
          -fomit-frame-pointer -ffunction-sections -fdata-sections -Iinclude -I../include
ARCH7  := -mcpu=arm7tdmi -mthumb -mthumb-interwork

# Unaligned accesses are not enabled in the AGB_FIRM kernel. ARMv5T is the newest version without instructions that
# need 8 byte alignment in this mode (ldrd, strd), which the compiler also uses for pairs of 32 bit values.
ARCH11 := -march=armv5t -marm -mfloat-abi=soft -mtp=soft -mno-unaligned-access -fPIE -fvisibility=hidden -D__ARM11__

WIFI      := $(wildcard source/wifi/*.c)
SOURCES7  := source/libc.c $(wildcard source/arm7/*.c source/arm7/*.s) $(WIFI)
SOURCES11 := source/libc.c $(wildcard source/arm11/*.c source/arm11/*.s) $(WIFI)
OBJECTS7  := $(patsubst source/%,$(BUILD)/7/%.o,$(SOURCES7))
OBJECTS11 := $(patsubst source/%,$(BUILD)/11/%.o,$(SOURCES11))

.PHONY: all clean

all: bin/core_3ds.bin bin/core_dsi.bin bin/remote_arm11.bin

clean:
	@rm -rf $(BUILD) bin

bin/%.bin: $(BUILD)/%.elf
	@mkdir -p $(@D)
	@$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)

$(BUILD)/core_%.elf: $(OBJECTS7) linker_arm7.ld
	@$(CC) -g $(ARCH7) -nostdlib -T linker_arm7.ld -Wl,--defsym=__run_start__=$(ADDR_$*),--gc-sections,-Map,$(BUILD)/core_$*.map \
		$(OBJECTS7) -lgcc -o $@

# start.s can only handle one type of relocation.
$(BUILD)/remote_arm11.elf: $(OBJECTS11) linker_arm11.ld
	@$(CC) -g $(ARCH11) -nostdlib -pie -T linker_arm11.ld -Wl,--gc-sections,--no-dynamic-linker,-z,notext,-Map,$(BUILD)/remote_arm11.map \
		$(OBJECTS11) -lgcc -o $@
	@if $(PREFIX)readelf -rW $@ | grep R_ARM_ | grep -v R_ARM_RELATIVE; then rm $@; false; fi

$(BUILD)/7/%.o: source/%
	@mkdir -p $(@D)
	@echo $(notdir $<)
	@$(CC) $(if $(filter %.s,$<),-x assembler-with-cpp,$(CFLAGS) -MMD -MP) $(ARCH7) -c $< -o $@

$(BUILD)/11/%.o: source/%
	@mkdir -p $(@D)
	@echo $(notdir $<) "(ARM11)"
	@$(CC) $(if $(filter %.s,$<),-x assembler-with-cpp,$(CFLAGS) -MMD -MP) $(ARCH11) -c $< -o $@

.PRECIOUS: $(BUILD)/%.elf
-include $(OBJECTS7:.o=.d) $(OBJECTS11:.o=.d)
