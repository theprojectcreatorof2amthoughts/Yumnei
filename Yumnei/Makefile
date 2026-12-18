CC = gcc
HOST_TRIPLE := $(shell $(CC) -dumpmachine 2>/dev/null)
ifeq ($(origin CC),file)
ifneq ($(findstring mingw,$(HOST_TRIPLE)),)
CC := clang --target=i686-elf
$(info Detected MinGW host compiler; using Clang's ELF i686 target for the 32-bit kernel.)
endif
endif
CFLAGS = -std=gnu11 -nostdlib -m32 -ffreestanding -O2 -Wall -Wextra -fno-common -fno-builtin -fno-pic -fno-pie -fno-stack-protector -mno-sse -mno-sse2 -mno-mmx -I.
LDFLAGS = -fuse-ld=lld -m32 -Wl,-m,elf_i386 -ffreestanding -nostdlib -no-pie -static -T linker.ld
BUILD_DIR = build
APPCOMPILER_DIR = appcompiler
GENERATED_CAPPS = kernel/apps/generated_capps.c
PACKAGED_CAPPS = $(APPCOMPILER_DIR)/commandline.capp $(APPCOMPILER_DIR)/number_guess.capp $(APPCOMPILER_DIR)/zayflight.capp
HDD_IMAGE = yumnei-data.img
BOOT_DISK_IMAGE = yumnei-hdd.img
SRC_DIRS = . kernel kernel/arch kernel/irq kernel/mm kernel/drivers kernel/kernel kernel/user kernel/apps kernel/fs kernel/shell

SRC_C = $(sort $(filter-out kernel/fs/ext2.c kernel/user/yex.c,$(wildcard $(addsuffix /*.c,$(SRC_DIRS)))))
SRC_S = $(sort $(wildcard $(addsuffix /*.S,$(SRC_DIRS))))

OBJ = $(patsubst %.S,$(BUILD_DIR)/%.o,$(SRC_S)) $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRC_C))

DEP = $(OBJ:.o=.d)
OUT = krnl.elf
ISO_IMAGE = yumnei.iso
ISO_STAGING_DIR = $(BUILD_DIR)/iso
LIMINE_DIR ?= ../tools/limine
LIMINE_BIN = $(LIMINE_DIR)/limine
LIMINE_BIOS_CD = $(LIMINE_DIR)/limine-bios-cd.bin
LIMINE_UEFI_CD = $(LIMINE_DIR)/limine-uefi-cd.bin

all: v21

v21: install-image

# The old 32-bit CAPP build is isolated from the V2.1 default.
legacy: $(GENERATED_CAPPS) $(OUT)
legacy-run:
	$(MAKE) -f Makefile.x86_64-smoke run
legacy-iso: $(ISO_IMAGE)
legacy-disk-image:
	$(MAKE) -f Makefile.x86_64-smoke disk

$(GENERATED_CAPPS): $(PACKAGED_CAPPS) tools/embed_capps.sh
	./tools/embed_capps.sh $@ $(PACKAGED_CAPPS)

$(APPCOMPILER_DIR)/commandline.capp: $(APPCOMPILER_DIR)/commandline.c $(APPCOMPILER_DIR)/lib.c $(APPCOMPILER_DIR)/lib.h
	$(MAKE) -C $(APPCOMPILER_DIR) commandline.capp

$(APPCOMPILER_DIR)/number_guess.capp: $(APPCOMPILER_DIR)/number_guess.c $(APPCOMPILER_DIR)/lib.c $(APPCOMPILER_DIR)/lib.h
	$(MAKE) -C $(APPCOMPILER_DIR) number_guess.capp

$(APPCOMPILER_DIR)/zayflight.capp: $(APPCOMPILER_DIR)/zayflight.c $(APPCOMPILER_DIR)/lib.c $(APPCOMPILER_DIR)/lib.h
	$(MAKE) -C $(APPCOMPILER_DIR) zayflight.capp

$(HDD_IMAGE): tools/create_data_disk.py
	@mkdir -p $(BUILD_DIR)
	@test -e $@ || python3 tools/create_data_disk.py $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT): $(GENERATED_CAPPS) $(OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) $(BUILD_DIR)/kernel/arch/boot.o $(filter-out $(BUILD_DIR)/kernel/arch/boot.o, $(OBJ)) -o $@

limine-tools:
	bash ../tools/fetch-limine.sh

$(ISO_IMAGE): $(OUT) ../iso/boot/limine/limine.conf limine-tools
	rm -rf $(ISO_STAGING_DIR)
	mkdir -p $(ISO_STAGING_DIR)/boot $(ISO_STAGING_DIR)/EFI/BOOT
	cp $(OUT) $(ISO_STAGING_DIR)/boot/krnl.elf
	cp ../iso/boot/limine/limine.conf $(ISO_STAGING_DIR)/boot/limine.conf
	cp $(LIMINE_DIR)/limine-bios.sys $(ISO_STAGING_DIR)/boot/limine-bios.sys
	cp $(LIMINE_BIOS_CD) $(ISO_STAGING_DIR)/boot/limine-bios-cd.bin
	cp $(LIMINE_UEFI_CD) $(ISO_STAGING_DIR)/boot/limine-uefi-cd.bin
	cp $(LIMINE_DIR)/BOOTX64.EFI $(ISO_STAGING_DIR)/EFI/BOOT/BOOTX64.EFI
	xorriso -as mkisofs -R -r -J -b boot/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus -apm-block-size 2048 --efi-boot boot/limine-uefi-cd.bin --efi-boot-part --efi-boot-image --protective-msdos-label $(ISO_STAGING_DIR) -o $@
	$(LIMINE_BIN) bios-install $@

$(BOOT_DISK_IMAGE): $(OUT) ../iso/boot/grub/grub.cfg tools/create_boot_disk.py rootfs
	python3 tools/create_boot_disk.py --overwrite --rootfs $(ROOTFS_DIR) $@ $(OUT) ../iso/boot/grub/grub.cfg

install-image:
	$(MAKE) -f Makefile.x86_64-smoke install-image

disk-image: $(BOOT_DISK_IMAGE)

run: $(OUT) $(HDD_IMAGE)
	qemu-system-x86_64 -machine accel=tcg -kernel $(OUT) \
		-drive file=$(HDD_IMAGE),format=raw,if=ide,index=0

run-iso: $(ISO_IMAGE) $(HDD_IMAGE)
	qemu-system-x86_64 -machine accel=tcg -boot d \
		-cdrom $(ISO_IMAGE) -drive file=$(HDD_IMAGE),format=raw,if=ide,index=0

run-disk-image: $(BOOT_DISK_IMAGE)
	qemu-system-x86_64 -machine accel=tcg -boot c \
		-drive file=$(BOOT_DISK_IMAGE),format=raw,if=ide,index=0

x86_64-smoke:
	$(MAKE) -f Makefile.x86_64-smoke check

x86_64-run:
	$(MAKE) -f Makefile.x86_64-smoke run

clean:
	rm -rf $(BUILD_DIR) build-x86_64 $(OUT) $(ISO_IMAGE) $(BOOT_DISK_IMAGE)
	$(MAKE) -C $(APPCOMPILER_DIR) clean

# Yumnei V2.1 root filesystem and package staging tools.
ROOTFS_DIR ?= build/rootfs
YPKG_EXAMPLE = build/packages/hello-1.0.0.ypkg

rootfs:
	python3 tools/mkrootfs.py --force $(ROOTFS_DIR)

package-example: $(YPKG_EXAMPLE)

$(YPKG_EXAMPLE): packages/examples/hello/package.json packages/examples/hello/exf/hello packages/examples/hello/ess/share/doc/hello/README tools/ypt.py
	@mkdir -p $(dir $@)
	python3 tools/ypt.py pack packages/examples/hello -o $@

test-ypt:
	python3 -m unittest discover -s tests -p 'test_ypt.py'

.PHONY: rootfs package-example test-ypt

.PHONY: all limine-tools install-image disk-image run run-iso run-disk-image x86_64-smoke x86_64-run clean

-include $(DEP)
