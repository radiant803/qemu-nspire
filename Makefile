# QEMU for the TI-Nspire CX II (ndless). Run: source env.sh && make -j8
Q   := src/qemu
N   := src/nspire
B   := build
CC  := nspire-gcc
OUT := qemu.tns

INC := -I$(N)/include -I$(N) -I$(B)/gen -I$(Q) -I$(Q)/hw -I$(Q)/target-i386 \
       -I$(Q)/tcg -I$(Q)/tcg/arm -I$(Q)/fpu
WARN := -Wall -Wno-unused -Wno-sign-compare -Wno-pointer-sign -Wno-missing-braces \
        -Wno-address-of-packed-member -Wno-stringop-truncation -Wno-format-truncation \
        -Wno-implicit-fallthrough -Wno-misleading-indentation -Wno-array-bounds \
        -Werror=implicit-function-declaration -Werror=int-conversion \
        -Werror=incompatible-pointer-types -Werror=return-type
BASE := -fmacro-prefix-map=src/= -marm -std=gnu99 -fcommon -fno-strict-aliasing -fwrapv \
        -fno-delete-null-pointer-checks -fno-tree-vectorize -ffunction-sections \
        -fdata-sections -fstack-usage -g1 -D__STDC_FORMAT_MACROS -D_GNU_SOURCE -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
QFLAGS := $(BASE) $(WARN) $(INC) -DNEED_CPU_H -DNDEBUG_UNUSED -include $(N)/nsp-force.h
NFLAGS := $(BASE) -Wall -Wextra -Wno-unused-parameter -I$(N) -I$(B)/gen

HOT  := exec.c translate-all.c cpu-exec.c tcg/tcg.c fpu/softfloat.c host-utils.c \
        target-i386/translate.c target-i386/op_helper.c target-i386/helper.c \
        hw/vga.c hw/ide/core.c hw/apic.c hw/i8259.c hw/dma.c hw/i8254.c hw/isa-bus.c \
        ioport.c qemu-timer.c block.c aio.c async.c cutils.c hw/pc.c hw/irq.c

COLD := target-i386/cpuid.c target-i386/machine.c dma-helpers.c rwhandler.c arch_init.c cpus.c monitor.c hw/loader.c vl.c \
        cache-utils.c qemu-malloc.c qemu-option.c module.c qemu-config.c \
        block/raw.c block/vdi.c block/vmdk.c block/vpc.c block/qcow.c block/qcow2.c \
        block/qcow2-refcount.c block/qcow2-cluster.c block/qcow2-snapshot.c block/qcow2-cache.c \
        aes.c blockdev.c \
        qint.c qstring.c qdict.c qlist.c qfloat.c qbool.c qjson.c json-lexer.c \
        json-streamer.c json-parser.c qerror.c error.c \
        readline.c console.c qemu-error.c osdep.c input.c savevm.c \
        qemu-char.c bitmap.c bitops.c notify.c qemu-timer-common.c iov.c \
        hw/i2c.c hw/smbus.c hw/smbus_eeprom.c hw/ps2.c hw/qdev.c hw/qdev-properties.c \
        hw/cdrom.c hw/fw_cfg.c hw/pci.c hw/pci_bridge.c hw/msix.c hw/msi.c hw/pci_host.c \
        hw/watchdog.c hw/serial.c hw/pcspk.c hw/pckbd.c hw/fdc.c hw/acpi.c hw/acpi_piix4.c \
        hw/apm.c hw/pm_smbus.c \
        hw/ide/atapi.c hw/ide/qdev.c hw/ide/pci.c hw/ide/isa.c hw/ide/piix.c \
        hw/vga-pci.c hw/vga-isa.c hw/mc146818rtc.c hw/ioapic.c hw/piix_pci.c hw/pc_piix.c \
        hw/vmport.c hw/smbios.c hw/multiboot.c hw/sysbus.c

NSP  := $(wildcard $(N)/*.c)
HOTO  := $(HOT:%.c=$(B)/%.o)
COLDO := $(COLD:%.c=$(B)/%.o)
NSPO  := $(NSP:$(N)/%.c=$(B)/nspire/%.o)
OBJS  := $(HOTO) $(COLDO) $(NSPO)
GEN  := $(B)/gen/qemu-options.def $(B)/gen/hmp-commands.h $(B)/gen/qmp-commands.h \
        $(B)/gen/trace.h $(B)/gen/nsp_roms.h $(B)/gen/nsp_fonts.h

all: $(OUT)

$(B)/gen/qemu-options.def: $(Q)/qemu-options.hx
	@mkdir -p $(@D); sh $(Q)/scripts/hxtool -h < $< > $@
$(B)/gen/hmp-commands.h: $(Q)/hmp-commands.hx
	@mkdir -p $(@D); sh $(Q)/scripts/hxtool -h < $< > $@
$(B)/gen/qmp-commands.h: $(Q)/qmp-commands.hx
	@mkdir -p $(@D); sh $(Q)/scripts/hxtool -h < $< > $@
$(B)/gen/trace.h: $(Q)/trace-events $(N)/tools/mktrace.py
	@mkdir -p $(@D); python3 $(N)/tools/mktrace.py $< $@
$(B)/gen/nsp_roms.h: $(N)/tools/mkroms.py $(Q)/pc-bios/bios.bin $(Q)/pc-bios/vgabios-stdvga.bin $(Q)/pc-bios/vgabios.bin
	@mkdir -p $(@D); python3 $< $@ $(Q)/pc-bios/bios.bin $(Q)/pc-bios/vgabios-stdvga.bin $(Q)/pc-bios/vgabios.bin

$(B)/gen/nsp_fonts.h: $(N)/tools/mkfont.py $(Q)/pc-bios/vgabios-stdvga.bin
	@mkdir -p $(@D); python3 $< $@ $(Q)/pc-bios/vgabios-stdvga.bin

$(HOTO): $(B)/%.o: $(Q)/%.c $(GEN) $(N)/nsp-force.h $(N)/nsp.h
	@mkdir -p $(@D); echo "  CC   $*"; $(CC) $(QFLAGS) -O2 -MMD -c $< -o $@
$(COLDO): $(B)/%.o: $(Q)/%.c $(GEN) $(N)/nsp-force.h $(N)/nsp.h
	@mkdir -p $(@D); echo "  CC   $*"; $(CC) $(QFLAGS) -Os -MMD -c $< -o $@
$(B)/nspire/q_%.o: $(N)/q_%.c $(GEN) $(N)/nsp-force.h $(N)/nsp.h
	@mkdir -p $(@D); echo "  CC   nspire/q_$*"; $(CC) $(QFLAGS) -O2 -MMD -c $< -o $@
$(B)/nspire/nsp_%.o: $(N)/nsp_%.c $(GEN) $(N)/nsp.h
	@mkdir -p $(@D); echo "  CC   nspire/nsp_$*"; $(CC) $(NFLAGS) -O2 -MMD -c $< -o $@

$(B)/vl.o: QFLAGS += -Dmain=qemu_main

$(B)/qemu.elf: $(OBJS)
	@echo "  LINK $@"; $(CC) -marm $(OBJS) -o $@ -Wl,--gc-sections -Wl,-Map,$(B)/qemu.map -lm

$(OUT): $(B)/qemu.elf
	@mkdir -p $(@D)
	genzehn --input $< --output $(B)/qemu.zehn --name "QEMU" --version 1 \
	  --author "QEMU project; Nspire port" --notice "QEMU 0.15.1 (GPLv2) for CX II" \
	  --compress --ndless-min 45 --ndless-rev-min 2016 --clickpad-support false --32MB-support false \
	  --240x320-support true --uses-lcd-blit true
	make-prg $(B)/qemu.zehn $@
	@ls -l $@

clean:
	rm -rf $(B)
.PHONY: all clean
-include $(OBJS:.o=.d)
