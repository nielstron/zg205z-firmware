# ZG-205Z-c: Zigbee router firmware for the HOBEIAN ZG-205Z/A (TLSR8258F512, 24 GHz radar).
# Built like Telink's sampleLight_8258 Eclipse configuration: all SDK sources for the 8258,
# --gc-sections, libs zb_router + drivers_8258 + soft-fp, SDK linker script.
# Run from the repo root inside the tc32 container (see build.sh); tools/fetch_sdk.sh provides sdk/.
SDK      := sdk/SDK_z
APP      := src
OUT      := build
BIN      := bin
NAME     ?= ZG205Z
TC       := sdk/tc32/bin/
PYTHON   ?= python3

DEFS := -DMCU_CORE_8258=1 -DMCU_STARTUP_8258=1 -DROUTER=1 $(EXTRA_DEFS)
# -O2 as Telink's projects. Do NOT use -Os: tc32-elf-gcc then emits switch jump tables as byte offsets but dispatches
# them as word address tables ("tloadr r3,[r3,r0]; tmov pc,r3"), so any switch jumps to garbage. First victim is
# flash_vdd_f_calib() inside cpu_wakeup_init(): the chip hung before user_init() (jump to 0xa101081a; SWire 0x6bc
# then reads 0xa1010821).
CFLAGS := -O2 -ffunction-sections -fdata-sections -Wall -fpack-struct -fshort-enums -finline-small-functions \
          -std=gnu99 -funsigned-char -fshort-wchar -fms-extensions -nostdlib -MMD -MP $(DEFS)
ASFLAGS := -DMCU_CORE_8258 -DMCU_STARTUP_8258
INC := -I$(APP) -I$(SDK)/apps/common -I$(SDK)/platform -I$(SDK)/proj/common -I$(SDK)/proj \
       -I$(SDK)/zigbee/common/includes -I$(SDK)/zigbee/zbapi -I$(SDK)/zigbee/bdb/includes -I$(SDK)/zigbee/gp \
       -I$(SDK)/zigbee/zcl -I$(SDK)/zigbee/ota -I$(SDK)/zigbee/wwah -I$(SDK)/zbhci

SDK_SRC := $(shell find $(SDK)/apps/common $(SDK)/platform $(SDK)/proj $(SDK)/zigbee $(SDK)/zbhci \
             \( -name '*.c' -o -name '*.S' \) | grep -v -E 'chip_(826x|8278|b91|b92|tl321x|tl721x)|/riscv/|boot/(826x|8278|b91|b92|tl321x|tl721x)|services/(b91|b92|tl321x|tl721x)')
APP_SRC := $(wildcard $(APP)/*.c)
OBJS := $(patsubst %,$(OUT)/%.o,$(SDK_SRC) $(APP_SRC))

ELF := $(OUT)/$(NAME).elf
BINF := $(BIN)/$(NAME).bin

all: $(BINF)

$(OUT)/%.c.o: %.c
	@mkdir -p $(dir $@)
	@$(TC)tc32-elf-gcc $(CFLAGS) $(INC) -c -o $@ $<

$(OUT)/%.S.o: %.S
	@mkdir -p $(dir $@)
	@$(TC)tc32-elf-gcc $(CFLAGS) $(ASFLAGS) $(INC) -c -o $@ $<

$(ELF): $(OBJS)
	@$(TC)tc32-elf-ld --gc-sections -nostartfiles -L$(SDK)/zigbee/lib/tc32 -L$(SDK)/platform/lib -L$(SDK)/platform/tc32 \
	  -T $(SDK)/platform/boot/8258/boot_8258.link -o $@ $(OBJS) -lzb_router -ldrivers_8258 -lsoft-fp
	@$(TC)tc32-elf-size $@

$(BINF): $(ELF)
	@mkdir -p $(BIN)
	@$(TC)tc32-elf-objcopy -O binary $< $@
	@$(PYTHON) sdk/tl_check_fw.py $@
	@$(PYTHON) sdk/zigbee_ota.py $@ -p $(BIN) -n $(NAME)
	@# transition for devices still on image type 0x023F (HW ID 63, builds 1.1..1.3): same firmware, OTA header 0x023F
	@$(PYTHON) sdk/zigbee_ota.py $@ -p $(BIN) -n $(NAME)-to-id70 -i 0x023F
	@$(TC)tc32-elf-objdump -d -S $< > $(OUT)/$(NAME).lst
	@ls -la $@

-include $(OBJS:.o=.d)

clean:
	rm -rf $(OUT)
.PHONY: all clean
