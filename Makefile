# Compiler and tools
CC = gcc
AS = as
LD = gcc

# Compiler flags
CFLAGS = -std=gnu99 -ffreestanding -O2 -Wall -Wextra -m32 -fno-pic -no-pie
ASFLAGS = --32
LDFLAGS = -ffreestanding -O2 -nostdlib -m32 -no-pie -lgcc

# Target files
KERNEL = myos.bin
OBJECTS = boot.o kernel.o gdt.o vga.o idt.o

# Default target
all: $(KERNEL)

# Link the kernel
$(KERNEL): $(OBJECTS)
	$(LD) -T linker.ld -o $@ $(LDFLAGS) $(OBJECTS)
	grub-file --is-x86-multiboot $@ || echo "Warning: No multiboot header detected"

# Compile assembly files
boot.o: boot.s
	$(AS) $(ASFLAGS) boot.s -o boot.o

# Compile C files
kernel.o: kernel.c
	$(CC) -c kernel.c -o kernel.o $(CFLAGS)

gdt.o: gdt.c gdt.h kernel.h
	$(CC) -c gdt.c -o gdt.o $(CFLAGS)

vga.o: vga.c vga.h kernel.h
	$(CC) -c vga.c -o vga.o $(CFLAGS)

idt.o: idt.c idt.h kernel.h gdt.h
	$(CC) -c idt.c -o idt.o $(CFLAGS)

# Create bootable ISO
iso: $(KERNEL)
	mkdir -p isodir/boot/grub
	cp $(KERNEL) isodir/boot/$(KERNEL)
	echo 'menuentry "My OS" {' > isodir/boot/grub/grub.cfg
	echo '    multiboot /boot/$(KERNEL)' >> isodir/boot/grub/grub.cfg
	echo '}' >> isodir/boot/grub/grub.cfg
	grub-mkrescue -o myos.iso isodir

# Create enhanced ISO with better GRUB config
iso-enhanced: $(KERNEL)
	mkdir -p isodir/boot/grub
	cp $(KERNEL) isodir/boot/$(KERNEL)
	cp grub-enhanced.cfg isodir/boot/grub/grub.cfg
	grub-mkrescue -o myos-enhanced.iso isodir

# Run the OS with QEMU
run: iso
	bash -c "qemu-system-x86_64 -cdrom myos.iso -boot d"

# Run the OS with QEMU and save serial output to debug.log
run-debug: iso
	bash -c "qemu-system-x86_64 -cdrom myos.iso -boot d -serial file:debug.log"
	@echo "Serial output saved to debug.log"

# Clean build files
clean:
	rm -f $(OBJECTS) $(KERNEL) myos.iso
	rm -rf isodir

.PHONY: all iso iso-enhanced run run-debug clean