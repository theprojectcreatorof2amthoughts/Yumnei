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
legacy-run: $(OUT) $(HDD_IMAGE)
	qemu-system-x86_64 -machine accel=tcg -kernel $(OUT) \
		-drive file=$(HDD_IMAGE),format=raw,if=ide,index=0
legacy-iso: $(ISO_IMAGE)
legacy-disk-image: $(BOOT_DISK_IMAGE)

