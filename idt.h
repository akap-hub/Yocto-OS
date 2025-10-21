#ifndef IDT_H
#define IDT_H

#include "kernel.h"

/* IDT Entry Structure */
struct idt_entry {
    uint16_t offset_low;     // Lower 16 bits of handler address
    uint16_t selector;       // Kernel segment selector
    uint8_t  zero;           // Always zero
    uint8_t  type_attr;      // Type and attributes
    uint16_t offset_high;    // Upper 16 bits of handler address
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;          // Size of IDT - 1
    uint32_t base;           // Address of the first idt_entry
} __attribute__((packed));

/* IDT Type and Attribute flags */
#define IDT_TYPE_INTERRUPT_32  0x8E    // 32-bit interrupt gate
#define IDT_TYPE_TRAP_32       0x8F    // 32-bit trap gate
#define IDT_TYPE_TASK_32       0x85    // 32-bit task gate

/* Common interrupt/exception numbers */
#define IDT_DIVIDE_ERROR       0x00    // Division by zero
#define IDT_DEBUG              0x01    // Debug exception
#define IDT_NMI                0x02    // Non-maskable interrupt
#define IDT_BREAKPOINT         0x03    // Breakpoint
#define IDT_OVERFLOW           0x04    // Overflow
#define IDT_BOUND_RANGE        0x05    // Bound range exceeded
#define IDT_INVALID_OPCODE     0x06    // Invalid opcode
#define IDT_DEVICE_NOT_AVAIL   0x07    // Device not available
#define IDT_DOUBLE_FAULT       0x08    // Double fault
#define IDT_INVALID_TSS        0x0A    // Invalid TSS
#define IDT_SEGMENT_NOT_PRES   0x0B    // Segment not present
#define IDT_STACK_FAULT        0x0C    // Stack fault
#define IDT_GENERAL_PROTECT    0x0D    // General protection fault
#define IDT_PAGE_FAULT         0x0E    // Page fault
#define IDT_RESERVED           0x0F    // Reserved
#define IDT_FPU_ERROR          0x10    // FPU error
#define IDT_ALIGNMENT_CHECK    0x11    // Alignment check
#define IDT_MACHINE_CHECK      0x12    // Machine check
#define IDT_SIMD_EXCEPTION     0x13    // SIMD floating point exception

/* Hardware interrupts (IRQs) */
#define IDT_IRQ0               0x20    // Timer
#define IDT_IRQ1               0x21    // Keyboard
#define IDT_IRQ2               0x22    // Cascade
#define IDT_IRQ3               0x23    // COM2
#define IDT_IRQ4               0x24    // COM1
#define IDT_IRQ5               0x25    // LPT2
#define IDT_IRQ6               0x26    // Floppy
#define IDT_IRQ7               0x27    // LPT1
#define IDT_IRQ8               0x28    // RTC
#define IDT_IRQ9               0x29    // Free
#define IDT_IRQ10              0x2A    // Free
#define IDT_IRQ11              0x2B    // Free
#define IDT_IRQ12              0x2C    // PS/2 Mouse
#define IDT_IRQ13              0x2D    // FPU
#define IDT_IRQ14              0x2E    // Primary ATA
#define IDT_IRQ15              0x2F    // Secondary ATA

/* Number of IDT entries */
#define IDT_ENTRIES            256

/* Function declarations */
void idt_set_entry(int index, uint32_t handler, uint16_t selector, uint8_t type_attr);
void idt_init(void);
void idt_load(uint32_t idt_ptr);

/* CPU and stack state structures */
struct cpu_state {
    uint32_t eax, ebx, ecx, edx;
    uint32_t esi, edi, esp, ebp;
} __attribute__((packed));

struct stack_state {
    uint32_t error_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
} __attribute__((packed));

/* Main interrupt handler */
void interrupt_handler(struct cpu_state cpu, struct stack_state stack, uint32_t interrupt);

/* PIC functions */
void pic_acknowledge(uint32_t interrupt);

#endif /* IDT_H */