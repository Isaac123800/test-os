CC = gcc
LD = ld
OBJCOPY = objcopy
NASM = nasm

CFLAGS = -m32 -ffreestanding -O2 \
         -Wall -Wextra -fno-pie -fno-stack-protector

INCLUDES = -Ikernel/common \
           -Ikernel/common/filesystem \
           -Ikernel/installer \
           -Ikernel/installed \
           -Iinclude

BUILD = build
IBUILD = $(BUILD)/installer
OBUILD = $(BUILD)/installed

all: iso

$(IBUILD) $(OBUILD):
	mkdir -p $@

# ==================================================
# COMMON SOURCE FILES - INSTALLER BUILD
# ==================================================

$(IBUILD)/terminal.o: kernel/common/terminal.c kernel/common/terminal.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/keyboard.o: kernel/common/keyboard.c kernel/common/keyboard.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/timer.o: kernel/common/timer.c kernel/common/timer.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/disk.o: kernel/common/disk.c kernel/common/disk.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/mbr.o: kernel/common/mbr.c kernel/common/mbr.h kernel/common/disk.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/blockdev.o: kernel/common/drivers/disk/blockdev.c include/blockdev.h kernel/common/disk.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/testfs.o: kernel/common/filesystem/testfs.c kernel/common/filesystem/testfs.h include/blockdev.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# ==================================================
# INSTALLATION MEDIA BUILD
# ==================================================

$(IBUILD)/boot.o: boot/boot.S | $(IBUILD)
	$(CC) -m32 -ffreestanding -fno-pie -c $< -o $@

$(IBUILD)/kernel.o: kernel/installed/kernel_main.c | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/shell.o: kernel/installed/shell.c kernel/installed/shell.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/fat32.o: kernel/installer/fat32.c kernel/installer/fat32.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/installer.o: kernel/installer/installer.c kernel/installer/installer.h | $(IBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(IBUILD)/kernel.elf: $(IBUILD)/boot.o $(IBUILD)/kernel.o $(IBUILD)/terminal.o $(IBUILD)/keyboard.o $(IBUILD)/timer.o $(IBUILD)/disk.o $(IBUILD)/mbr.o $(IBUILD)/fat32.o $(IBUILD)/shell.o $(IBUILD)/installer.o $(IBUILD)/blockdev.o $(IBUILD)/testfs.o $(IBUILD)/installed-kernel-data.o $(IBUILD)/bootloader-data.o linker.ld
	$(LD) -m elf_i386 -T linker.ld -nostdlib -o $@ \
	    $(IBUILD)/boot.o $(IBUILD)/kernel.o $(IBUILD)/terminal.o \
	    $(IBUILD)/keyboard.o $(IBUILD)/timer.o $(IBUILD)/disk.o \
	    $(IBUILD)/mbr.o $(IBUILD)/fat32.o $(IBUILD)/shell.o \
	    $(IBUILD)/installer.o $(IBUILD)/blockdev.o $(IBUILD)/testfs.o \
	    $(IBUILD)/installed-kernel-data.o $(IBUILD)/bootloader-data.o

# ==================================================
# INSTALLED OPERATING SYSTEM BUILD
# ==================================================

$(OBUILD)/entry.o: boot/installed/entry.asm | $(OBUILD)
	$(NASM) -f elf32 $< -o $@

$(OBUILD)/kernel.o: kernel/installed/kernel_main.c | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/terminal.o: kernel/common/terminal.c kernel/common/terminal.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/keyboard.o: kernel/common/keyboard.c kernel/common/keyboard.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/timer.o: kernel/common/timer.c kernel/common/timer.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/disk.o: kernel/common/disk.c kernel/common/disk.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/mbr.o: kernel/common/mbr.c kernel/common/mbr.h kernel/common/disk.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/shell.o: kernel/installed/shell.c kernel/installed/shell.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -DTESTOS_INSTALLED -c $< -o $@

$(OBUILD)/blockdev.o: kernel/common/drivers/disk/blockdev.c include/blockdev.h kernel/common/disk.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/testfs.o: kernel/common/filesystem/testfs.c kernel/common/filesystem/testfs.h include/blockdev.h | $(OBUILD)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBUILD)/installed-test.elf: $(OBUILD)/entry.o $(OBUILD)/kernel.o $(OBUILD)/terminal.o $(OBUILD)/keyboard.o $(OBUILD)/timer.o $(OBUILD)/disk.o $(OBUILD)/mbr.o $(OBUILD)/shell.o $(OBUILD)/blockdev.o $(OBUILD)/testfs.o linker-installed.ld
	$(LD) -m elf_i386 -T linker-installed.ld -nostdlib -o $@ \
	    $(OBUILD)/entry.o $(OBUILD)/kernel.o $(OBUILD)/terminal.o \
	    $(OBUILD)/keyboard.o $(OBUILD)/timer.o $(OBUILD)/disk.o \
	    $(OBUILD)/mbr.o $(OBUILD)/shell.o $(OBUILD)/blockdev.o \
	    $(OBUILD)/testfs.o

$(OBUILD)/installed-kernel.bin: $(OBUILD)/installed-test.elf
	$(OBJCOPY) -O binary $< $@

# ==================================================
# EMBED INSTALLED KERNEL IN INSTALLATION MEDIA
# ==================================================

$(IBUILD)/installed-kernel-data.o: $(OBUILD)/installed-kernel.bin | $(IBUILD)
	cp $(OBUILD)/installed-kernel.bin $(IBUILD)/installed-kernel.bin
	cd $(IBUILD) && $(LD) -m elf_i386 -r -b binary installed-kernel.bin -o installed-kernel-data.o

$(IBUILD)/bootloader-data.o: $(BUILD)/bootloader-combined.bin | $(IBUILD)
	cp $(BUILD)/bootloader-combined.bin $(IBUILD)/bootloader-combined.bin
	cd $(IBUILD) && $(LD) -m elf_i386 -r -b binary bootloader-combined.bin -o bootloader-data.o

# ==================================================
# INSTALLATION ISO
# ==================================================

iso: $(IBUILD)/kernel.elf
	grub-file --is-x86-multiboot $(IBUILD)/kernel.elf
	mkdir -p $(BUILD)/isodir/boot/grub
	cp $(IBUILD)/kernel.elf $(BUILD)/isodir/boot/kernel.elf
	cp boot/grub/grub.cfg $(BUILD)/isodir/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/test-os.iso $(BUILD)/isodir

run: iso
	qemu-system-i386 -cdrom $(BUILD)/test-os.iso

# ==================================================
# CUSTOM BIOS BOOTLOADER
# ==================================================

$(BUILD)/bootloader-combined.bin: boot/installed/boot-new.asm | $(BUILD)
	$(NASM) -f bin $< -o $@

$(BUILD)/boot-sector.bin: $(BUILD)/bootloader-combined.bin
	dd if=$< of=$@ bs=512 count=1 status=none

$(BUILD)/boot-payload.bin: $(BUILD)/bootloader-combined.bin
	dd if=$< of=$@ bs=512 skip=1 status=none

bootloader: $(BUILD)/boot-sector.bin $(BUILD)/boot-payload.bin

installed: $(OBUILD)/installed-kernel.bin

clean:
	rm -rf $(BUILD)

.PHONY: all iso run bootloader installed clean
