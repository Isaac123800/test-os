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

$(BUILD)/shell.o: kernel/shell.c kernel/shell.h kernel/terminal.h kernel/keyboard.h kernel/disk.h kernel/tfs.h kernel/mbr.h kernel/installer.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/installer.o: kernel/installer.c kernel/installer.h kernel/terminal.h kernel/keyboard.h kernel/disk.h kernel/mbr.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/tfs.o $(BUILD)/fat32.o $(BUILD)/shell.o $(BUILD)/installer.o linker.ld
	$(LD) -m elf_i386 -T linker.ld -nostdlib \
	    -o $@ $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/timer.o $(BUILD)/disk.o $(BUILD)/mbr.o $(BUILD)/tfs.o $(BUILD)/fat32.o $(BUILD)/shell.o $(BUILD)/installer.o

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
