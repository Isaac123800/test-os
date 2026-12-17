
CC = gcc
LD = ld

CFLAGS = -m32 -ffreestanding -O2 \
         -Wall -Wextra -fno-pie -fno-stack-protector

BUILD = build

all: iso

$(BUILD):
	mkdir -p $(BUILD)

# Assembly boot entry
$(BUILD)/boot.o: boot/boot.S | $(BUILD)
	$(CC) -m32 -ffreestanding -fno-pie -c $< -o $@

# Main kernel
$(BUILD)/kernel.o: kernel/kernel_main.c kernel/terminal.h kernel/shell.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# Terminal system
$(BUILD)/terminal.o: kernel/terminal.c kernel/terminal.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# Keyboard driver
$(BUILD)/keyboard.o: kernel/keyboard.c kernel/keyboard.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# Shell
$(BUILD)/shell.o: kernel/shell.c kernel/shell.h kernel/terminal.h kernel/keyboard.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# Link kernel
$(BUILD)/kernel.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/shell.o linker.ld
	$(LD) -m elf_i386 -T linker.ld -nostdlib \
	    -o $@ $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/terminal.o $(BUILD)/keyboard.o $(BUILD)/shell.o

# Generate ISO
iso: $(BUILD)/kernel.elf
	grub-file --is-x86-multiboot $(BUILD)/kernel.elf
	mkdir -p $(BUILD)/isodir/boot/grub
	cp $(BUILD)/kernel.elf $(BUILD)/isodir/boot/kernel.elf
	cp boot/grub/grub.cfg $(BUILD)/isodir/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/test-os.iso $(BUILD)/isodir

# Run in QEMU
run: iso
	qemu-system-i386 -cdrom $(BUILD)/test-os.iso

# Clean build files
clean:
	rm -rf $(BUILD)

.PHONY: all iso run clean
