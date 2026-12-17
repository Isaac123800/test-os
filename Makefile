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

$(BUILD)/kernel.o: kernel/kernel_main.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(BUILD)/boot.o $(BUILD)/kernel.o linker.ld
	$(LD) -m elf_i386 -T linker.ld -nostdlib \
	    -o $@ $(BUILD)/boot.o $(BUILD)/kernel.o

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
