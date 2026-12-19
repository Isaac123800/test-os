CC = gcc
LD = ld

CFLAGS = -m32 -ffreestanding -O2 \
         -Wall -Wextra -fno-pie -fno-stack-protector

BUILD = build

all: iso

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.o: boot/boot.S | $(BUILD)
	$(CC) -m32 -ffreestanding -fno-pie -c $< -o $@

$(BUILD)/kernel.o: kernel/kernel_main.c kernel/terminal.h kernel/shell.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/terminal.o: kernel/terminal.c kernel/terminal.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/keyboard.o: kernel/keyboard.c kernel/keyboard.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/timer.o: kernel/timer.c kernel/timer.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/disk.o: kernel/disk.c kernel/disk.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/mbr.o: kernel/mbr.c kernel/mbr.h kernel/disk.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/tfs.o: kernel/tfs.c kernel/tfs.h kernel/disk.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fat32.o: kernel/fat32.c kernel/fat32.h kernel/disk.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/shell.o: kernel/shell.c kernel/shell.h kernel/terminal.h kernel/keyboard.h kernel/disk.h kernel/mbr.h kernel/installer.h kernel/filesystem/testfs.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/blockdev.o: kernel/drivers/disk/blockdev.c include/blockdev.h kernel/disk.h | $(BUILD)
	$(CC) $(CFLAGS) -Iinclude -c $< -o $@

$(BUILD)/testfs.o: kernel/filesystem/testfs.c kernel/filesystem/testfs.h include/blockdev.h | $(BUILD)
	$(CC) $(CFLAGS) -Iinclude -c $< -o $@

$(BUILD)/installer.o: kernel/installer.c kernel/installer.h kernel/terminal.h kernel/keyboard.h kernel/disk.h kernel/mbr.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/fat32.o $(BUILD)/shell.o $(BUILD)/installer.o $(BUILD)/blockdev.o $(BUILD)/testfs.o $(BUILD)/installed-kernel-data.o linker.ld
	$(LD) -m elf_i386 -T linker.ld -nostdlib \
	    -o $@ $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/fat32.o $(BUILD)/shell.o $(BUILD)/installer.o $(BUILD)/blockdev.o $(BUILD)/testfs.o $(BUILD)/installed-kernel-data.o


$(BUILD)/installer_stub.o: kernel/installer_stub.c kernel/terminal.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# Independently linked installed kernel.
$(BUILD)/installed-entry.o: boot/installed/entry.asm | $(BUILD)
	nasm -f elf32 $< -o $@

$(BUILD)/installed-test.elf: $(BUILD)/installed-entry.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/shell.o $(BUILD)/installer_stub.o $(BUILD)/blockdev.o $(BUILD)/testfs.o linker-installed.ld
	$(LD) -m elf_i386 -T linker-installed.ld -nostdlib -o $@ $(BUILD)/installed-entry.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/shell.o $(BUILD)/installer_stub.o $(BUILD)/blockdev.o $(BUILD)/testfs.o

$(BUILD)/installed-kernel.bin: $(BUILD)/installed-test.elf
	objcopy -O binary $< $@

$(BUILD)/installed-kernel-data.o: $(BUILD)/installed-kernel.bin
	cd $(BUILD) && $(LD) -m elf_i386 -r -b binary installed-kernel.bin -o installed-kernel-data.o

iso: $(BUILD)/kernel.elf
	grub-file --is-x86-multiboot $(BUILD)/kernel.elf
	mkdir -p $(BUILD)/isodir/boot/grub
	cp $(BUILD)/kernel.elf $(BUILD)/isodir/boot/kernel.elf
	cp boot/grub/grub.cfg $(BUILD)/isodir/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/test-os.iso $(BUILD)/isodir

run: iso
	qemu-system-i386 -cdrom $(BUILD)/test-os.iso

clean:
	rm -rf $(BUILD)

.PHONY: all iso run clean
