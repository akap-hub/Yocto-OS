#include "idt.h"
#include "gdt.h"

/* IDT entries array */
static struct idt_entry idt[IDT_ENTRIES];
static struct idt_ptr idt_pointer;

void idt_set_entry(int index, uint32_t handler, uint16_t selector, uint8_t type_attr)
{
    idt[index].offset_low = handler & 0xFFFF;
    idt[index].offset_high = (handler >> 16) & 0xFFFF;
    idt[index].selector = selector;
    idt[index].zero = 0;
    idt[index].type_attr = type_attr;
}

void idt_init(void)
{
    idt_pointer.limit = (sizeof(struct idt_entry) * IDT_ENTRIES) - 1;
    idt_pointer.base = (uint32_t)&idt;
    
    /* Clear all IDT entries */
    for (int i = 0; i < IDT_ENTRIES; i++) {
        idt_set_entry(i, 0, 0, 0);
    }
    
    /* Declare external interrupt handlers */
    extern void interrupt_handler_0(void);  extern void interrupt_handler_1(void);
    extern void interrupt_handler_2(void);  extern void interrupt_handler_3(void);
    extern void interrupt_handler_4(void);  extern void interrupt_handler_5(void);
    extern void interrupt_handler_6(void);  extern void interrupt_handler_7(void);
    extern void interrupt_handler_8(void);  extern void interrupt_handler_10(void);
    extern void interrupt_handler_11(void); extern void interrupt_handler_12(void);
    extern void interrupt_handler_13(void); extern void interrupt_handler_14(void);
    extern void interrupt_handler_32(void); extern void interrupt_handler_33(void);
    
    /* Set up exception handlers (0-31) */
    idt_set_entry(0,  (uint32_t)interrupt_handler_0,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(1,  (uint32_t)interrupt_handler_1,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(2,  (uint32_t)interrupt_handler_2,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(3,  (uint32_t)interrupt_handler_3,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(4,  (uint32_t)interrupt_handler_4,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(5,  (uint32_t)interrupt_handler_5,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(6,  (uint32_t)interrupt_handler_6,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(7,  (uint32_t)interrupt_handler_7,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(8,  (uint32_t)interrupt_handler_8,  KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(10, (uint32_t)interrupt_handler_10, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(11, (uint32_t)interrupt_handler_11, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(12, (uint32_t)interrupt_handler_12, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(13, (uint32_t)interrupt_handler_13, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    idt_set_entry(14, (uint32_t)interrupt_handler_14, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);
    
    /* Set up IRQ handlers (32-47) */
    idt_set_entry(32, (uint32_t)interrupt_handler_32, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);  // Timer
    idt_set_entry(33, (uint32_t)interrupt_handler_33, KERNEL_CODE_SEGMENT, IDT_TYPE_INTERRUPT_32);  // Keyboard
    
    /* Load the IDT */
    idt_load((uint32_t)&idt_pointer);
}

/* Assembly function to load IDT */
void idt_load(uint32_t idt_ptr)
{
    asm volatile ("lidt %0" : : "m" (*(struct idt_ptr*)idt_ptr));
}

/* Structures are defined in idt.h */

/* PIC ports and constants */
#define PIC1_PORT_A 0x20
#define PIC2_PORT_A 0xA0
#define PIC1_START_INTERRUPT 0x20
#define PIC2_START_INTERRUPT 0x28
#define PIC2_END_INTERRUPT (PIC2_START_INTERRUPT + 7)
#define PIC_ACK 0x20

/* PIC acknowledge function */
void pic_acknowledge(uint32_t interrupt)
{
    if (interrupt < PIC1_START_INTERRUPT || interrupt > PIC2_END_INTERRUPT) {
        return;
    }
    
    if (interrupt < PIC2_START_INTERRUPT) {
        outb(PIC1_PORT_A, PIC_ACK);  /* Acknowledge PIC1 */
    } else {
        outb(PIC2_PORT_A, PIC_ACK);  /* Acknowledge PIC2 */
        outb(PIC1_PORT_A, PIC_ACK);  /* Also acknowledge PIC1 (cascade) */
    }
}

/* Main interrupt handler - called from assembly */
void interrupt_handler(struct cpu_state cpu, struct stack_state stack, uint32_t interrupt)
{
    /* Handle different types of interrupts */
    if (interrupt < 32) {
        /* CPU Exception */
        const char* exception_messages[] = {
            "Division by Zero", "Debug Exception", "Non-Maskable Interrupt", "Breakpoint",
            "Overflow", "Bound Range Exceeded", "Invalid Opcode", "Device Not Available",
            "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS", "Segment Not Present",
            "Stack Fault", "General Protection Fault", "Page Fault", "Reserved",
            "FPU Error", "Alignment Check", "Machine Check", "SIMD Exception"
        };
        
        /* For now, halt on exceptions */
        asm volatile ("cli; hlt" : : : "memory");
        
    } else if (interrupt >= PIC1_START_INTERRUPT && interrupt <= PIC2_END_INTERRUPT) {
        /* Hardware interrupt (IRQ) */
        uint32_t irq = interrupt - PIC1_START_INTERRUPT;
        
        switch (irq) {
            case 0:  /* Timer */
                /* Timer tick - do nothing for now */
                break;
                
            case 1:  /* Keyboard */
                /* Read scan code to clear interrupt */
                inb(0x60);  /* Read from keyboard data port */
                break;
                
            default:
                /* Other hardware interrupts */
                break;
        }
        
        /* Acknowledge the PIC */
        pic_acknowledge(interrupt);
    }
}

/* Assembly interrupt handler stubs following the specification exactly */

/* Assembly interrupt handler stubs */
__asm__(
    ".global common_interrupt_handler\n"
    "common_interrupt_handler:\n"
    "pusha\n"                 /* Push all general purpose registers */
    "push %ds\n"              /* Save data segment */
    "push %es\n"
    "push %fs\n" 
    "push %gs\n"
    "mov $0x10, %ax\n"        /* Load kernel data segment */
    "mov %ax, %ds\n"
    "mov %ax, %es\n"
    "mov %ax, %fs\n"
    "mov %ax, %gs\n"
    "call interrupt_handler\n" /* Call C handler */
    "pop %gs\n"               /* Restore segments */
    "pop %fs\n"
    "pop %es\n"
    "pop %ds\n"
    "popa\n"                  /* Restore all registers */
    "add $8, %esp\n"          /* Remove error code and interrupt number */
    "iret\n"                  /* Return from interrupt */
);

/* Forward declarations for handler functions */
extern void interrupt_handler_0(void);
extern void interrupt_handler_1(void);
extern void interrupt_handler_2(void);
extern void interrupt_handler_3(void);
extern void interrupt_handler_4(void);
extern void interrupt_handler_5(void);
extern void interrupt_handler_6(void);
extern void interrupt_handler_7(void);
extern void interrupt_handler_8(void);
extern void interrupt_handler_9(void);
extern void interrupt_handler_10(void);
extern void interrupt_handler_11(void);
extern void interrupt_handler_12(void);
extern void interrupt_handler_13(void);
extern void interrupt_handler_14(void);
extern void interrupt_handler_15(void);
extern void interrupt_handler_16(void);
extern void interrupt_handler_17(void);
extern void interrupt_handler_18(void);
extern void interrupt_handler_19(void);
extern void interrupt_handler_32(void);
extern void interrupt_handler_33(void);
extern void interrupt_handler_34(void);
extern void interrupt_handler_35(void);
extern void interrupt_handler_36(void);
extern void interrupt_handler_37(void);
extern void interrupt_handler_38(void);
extern void interrupt_handler_39(void);

/* Assembly macros for specific interrupt handlers */
#define NO_ERROR_CODE_INTERRUPT_HANDLER(num) \
    __asm__( \
        ".global interrupt_handler_" #num "\n" \
        "interrupt_handler_" #num ":\n" \
        "push $0\n" \
        "push $" #num "\n" \
        "jmp common_interrupt_handler\n" \
    );

#define ERROR_CODE_INTERRUPT_HANDLER(num) \
    __asm__( \
        ".global interrupt_handler_" #num "\n" \
        "interrupt_handler_" #num ":\n" \
        "push $" #num "\n" \
        "jmp common_interrupt_handler\n" \
    );/* Generate all interrupt handlers following specification */
NO_ERROR_CODE_INTERRUPT_HANDLER(0)   /* Division by Zero */
NO_ERROR_CODE_INTERRUPT_HANDLER(1)   /* Debug */
NO_ERROR_CODE_INTERRUPT_HANDLER(2)   /* NMI */
NO_ERROR_CODE_INTERRUPT_HANDLER(3)   /* Breakpoint */
NO_ERROR_CODE_INTERRUPT_HANDLER(4)   /* Overflow */
NO_ERROR_CODE_INTERRUPT_HANDLER(5)   /* Bound Range */
NO_ERROR_CODE_INTERRUPT_HANDLER(6)   /* Invalid Opcode */
NO_ERROR_CODE_INTERRUPT_HANDLER(7)   /* Device Not Available */
ERROR_CODE_INTERRUPT_HANDLER(8)      /* Double Fault - HAS ERROR CODE */
NO_ERROR_CODE_INTERRUPT_HANDLER(9)   /* Coprocessor Segment Overrun */
ERROR_CODE_INTERRUPT_HANDLER(10)     /* Invalid TSS - HAS ERROR CODE */
ERROR_CODE_INTERRUPT_HANDLER(11)     /* Segment Not Present - HAS ERROR CODE */
ERROR_CODE_INTERRUPT_HANDLER(12)     /* Stack Fault - HAS ERROR CODE */
ERROR_CODE_INTERRUPT_HANDLER(13)     /* General Protection - HAS ERROR CODE */
ERROR_CODE_INTERRUPT_HANDLER(14)     /* Page Fault - HAS ERROR CODE */
NO_ERROR_CODE_INTERRUPT_HANDLER(15)  /* Reserved */
NO_ERROR_CODE_INTERRUPT_HANDLER(16)  /* FPU Error */
ERROR_CODE_INTERRUPT_HANDLER(17)     /* Alignment Check - HAS ERROR CODE */
NO_ERROR_CODE_INTERRUPT_HANDLER(18)  /* Machine Check */
NO_ERROR_CODE_INTERRUPT_HANDLER(19)  /* SIMD Exception */

/* IRQ handlers (32-47) */
NO_ERROR_CODE_INTERRUPT_HANDLER(32)  /* IRQ0 - Timer */
NO_ERROR_CODE_INTERRUPT_HANDLER(33)  /* IRQ1 - Keyboard */
NO_ERROR_CODE_INTERRUPT_HANDLER(34)  /* IRQ2 - Cascade */
NO_ERROR_CODE_INTERRUPT_HANDLER(35)  /* IRQ3 - COM2 */
NO_ERROR_CODE_INTERRUPT_HANDLER(36)  /* IRQ4 - COM1 */
NO_ERROR_CODE_INTERRUPT_HANDLER(37)  /* IRQ5 - LPT2 */
NO_ERROR_CODE_INTERRUPT_HANDLER(38)  /* IRQ6 - Floppy */
NO_ERROR_CODE_INTERRUPT_HANDLER(39)  /* IRQ7 - LPT1 */