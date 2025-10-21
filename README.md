# Simple Hello World OS (x86_64)

This is a minimal x86_64 operating system that puts "Hello World!" in the RAX register and runs on QEMU.

## Prerequisites

You need a cross-compiler for x86_64-elf and QEMU:

### On Ubuntu/Debian:
```bash
sudo apt-get install build-essential qemu-system-x86
```

### Cross-compiler setup:
You'll need to build or install an x86_64-elf cross-compiler. You can:
1. Build it from source following the OSDev wiki
2. Use a package manager that provides it

## Building

Build the kernel:
```bash
make
```

## Testing

Test with QEMU:
```bash
make test
```

## What it does

The OS:
1. Boots using Multiboot2 specification
2. Sets up a basic stack
3. Calls the kernel_main() function
4. Puts a pointer to "Hello World!" string in the RAX register (x86_64)
5. Halts the system

## Files

- `boot.s` - Assembly bootstrap code with multiboot2 header
- `kernel.c` - Main kernel code that puts "Hello World!" in RAX
- `linker.ld` - Linker script defining memory layout
- `Makefile` - Build configuration

## Notes

The kernel puts the address of the "Hello World!" string in the RAX register (64-bit version of EAX). To examine the RAX register value, you can use QEMU monitor commands or attach a debugger.