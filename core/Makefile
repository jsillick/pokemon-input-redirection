ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/base_rules

# The WiFi code as flat binaries. The address can't be changed later.
#  3ds: Behind the ROM cache of nds-bootstrap (retail DS games) in the extra RAM that only the 3DS has.
#  dsi: In normal RAM. Only for the test program.
ADDR_3ds := 0x0DFCC000
ADDR_dsi := 0x02D00000

BUILD  := build
ARCH   := -mcpu=arm7tdmi -mthumb -mthumb-interwork
CFLAGS := -g -std=gnu11 -Wall -Wextra -Werror -O2 $(ARCH) -ffreestanding -fno-tree-loop-distribute-patterns \
          -fomit-frame-pointer -ffunction-sections -fdata-sections -Iinclude -I../include

SOURCES := $(wildcard source/*.c source/*.s source/wifi/*.c)
OBJECTS := $(patsubst source/%,$(BUILD)/%.o,$(SOURCES))

.PHONY: all clean

all: bin/core_3ds.bin bin/core_dsi.bin

clean:
	@rm -rf $(BUILD) bin

bin/%.bin: $(BUILD)/%.elf
	@mkdir -p $(@D)
	@$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)

$(BUILD)/core_%.elf: $(OBJECTS) linker.ld
	@$(CC) -g $(ARCH) -nostdlib -T linker.ld -Wl,--defsym=__run_start__=$(ADDR_$*),--gc-sections,-Map,$(BUILD)/core_$*.map \
		$(OBJECTS) -lgcc -o $@

$(BUILD)/%.c.o: source/%.c
	@mkdir -p $(@D)
	@echo $(notdir $<)
	@$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.s.o: source/%.s
	@mkdir -p $(@D)
	@echo $(notdir $<)
	@$(CC) $(ARCH) -x assembler-with-cpp -c $< -o $@

.PRECIOUS: $(BUILD)/core_%.elf
-include $(OBJECTS:.o=.d)
