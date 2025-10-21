#include <stddef.h>
#include <stdint.h>

/* This kernel is for i386 targets. */
#if !defined(__i386__)
#error "This kernel needs to be compiled with a i386 compiler"
#endif

/* GDT (Global Descriptor Table) Implementation */
struct gdt_entry {
    uint16_t limit_low;      // Lower 16 bits of limit
    uint16_t base_low;       // Lower 16 bits of base
    uint8_t  base_middle;    // Next 8 bits of base
    uint8_t  access;         // Access flags
    uint8_t  granularity;    // Granularity and upper limit bits
    uint8_t  base_high;      // Upper 8 bits of base
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;          // Upper 16 bits of all selector limits
    uint32_t base;           // Address of the first gdt_entry struct
} __attribute__((packed));

/* GDT entries */
static struct gdt_entry gdt[3];
static struct gdt_ptr gdt_pointer;

/* GDT Access byte flags */
#define GDT_ACCESS_PRESENT     0x80    // Present bit
#define GDT_ACCESS_RING0       0x00    // Ring 0 (kernel mode)
#define GDT_ACCESS_RING3       0x60    // Ring 3 (user mode)
#define GDT_ACCESS_SYSTEM      0x10    // System/Code-Data segment
#define GDT_ACCESS_EXECUTABLE  0x08    // Executable (code segment)
#define GDT_ACCESS_READABLE    0x02    // Readable (code segment)
#define GDT_ACCESS_WRITABLE    0x02    // Writable (data segment)

/* GDT Granularity byte flags */
#define GDT_GRAN_4K            0x80    // 4KB granularity
#define GDT_GRAN_32BIT         0x40    // 32-bit protected mode
#define GDT_GRAN_LIMIT_HIGH    0x0F    // Upper 4 bits of limit mask

/* Segment selectors */
#define KERNEL_CODE_SEGMENT    0x08    // GDT entry 1
#define KERNEL_DATA_SEGMENT    0x10    // GDT entry 2

/* Function declarations */
void gdt_set_entry(int index, uint32_t base, uint32_t limit, uint8_t access, uint8_t granularity);
void gdt_init(void);
void gdt_flush(uint32_t gdt_ptr);

/* VGA text mode framebuffer starts at 0xB8000 */
#define VGA_MEMORY 0xB8000
/* 80 columns 25 rows */
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

/* Terminal state - global variables */
static size_t terminal_row;
static size_t terminal_column;
static uint8_t terminal_color;
static uint16_t* terminal_buffer;

/* Function declarations */
void terminal_initialize(void);
void terminal_putchar(char c);
void terminal_putentryat(char c, uint8_t color, size_t x, size_t y);
void terminal_setcolor(uint8_t color);
void terminal_writestring_new(const char* data);

/* VGA color codes */
enum vga_color {
	VGA_COLOR_BLACK = 0,
	VGA_COLOR_BLUE = 1,
	VGA_COLOR_GREEN = 2,
	VGA_COLOR_CYAN = 3,
	VGA_COLOR_RED = 4,
	VGA_COLOR_MAGENTA = 5,
	VGA_COLOR_BROWN = 6,
	VGA_COLOR_LIGHT_GREY = 7,
	VGA_COLOR_DARK_GREY = 8,
	VGA_COLOR_LIGHT_BLUE = 9,
	VGA_COLOR_LIGHT_GREEN = 10,
	VGA_COLOR_LIGHT_CYAN = 11,
	VGA_COLOR_LIGHT_RED = 12,
	VGA_COLOR_LIGHT_MAGENTA = 13,
	VGA_COLOR_LIGHT_BROWN = 14,
	VGA_COLOR_WHITE = 15,
	VGA_COLOR_YELLOW = VGA_COLOR_LIGHT_BROWN, /* Alias for yellow */
};

/* GDT Implementation */
void gdt_set_entry(int index, uint32_t base, uint32_t limit, uint8_t access, uint8_t granularity)
{
    gdt[index].base_low = (base & 0xFFFF);
    gdt[index].base_middle = (base >> 16) & 0xFF;
    gdt[index].base_high = (base >> 24) & 0xFF;
    
    gdt[index].limit_low = (limit & 0xFFFF);
    gdt[index].granularity = (limit >> 16) & 0x0F;
    gdt[index].granularity |= granularity & 0xF0;
    
    gdt[index].access = access;
}

void gdt_init(void)
{
    gdt_pointer.limit = (sizeof(struct gdt_entry) * 3) - 1;
    gdt_pointer.base = (uint32_t)&gdt;
    
    /* NULL descriptor (index 0) */
    gdt_set_entry(0, 0, 0, 0, 0);
    
    /* Kernel code segment (index 1) */
    gdt_set_entry(1, 0, 0xFFFFFFFF, 
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_SYSTEM | 
                  GDT_ACCESS_EXECUTABLE | GDT_ACCESS_READABLE, 
                  GDT_GRAN_4K | GDT_GRAN_32BIT | GDT_GRAN_LIMIT_HIGH);
    
    /* Kernel data segment (index 2) */
    gdt_set_entry(2, 0, 0xFFFFFFFF,
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_SYSTEM | 
                  GDT_ACCESS_WRITABLE,
                  GDT_GRAN_4K | GDT_GRAN_32BIT | GDT_GRAN_LIMIT_HIGH);
    
    gdt_flush((uint32_t)&gdt_pointer);
}

/* Assembly function to load GDT and update segment registers */
void gdt_flush(uint32_t gdt_ptr)
{
    asm volatile (
        "lgdt (%0)        \n\t"  // Load GDT
        "mov $0x10, %%ax  \n\t"  // Load kernel data segment (0x10)
        "mov %%ax, %%ds   \n\t"  // Set data segment
        "mov %%ax, %%es   \n\t"  // Set extra segment
        "mov %%ax, %%fs   \n\t"  // Set FS segment
        "mov %%ax, %%gs   \n\t"  // Set GS segment
        "mov %%ax, %%ss   \n\t"  // Set stack segment
        "ljmp $0x08, $flush_cs \n\t"  // Far jump to reload code segment
        "flush_cs:        \n\t"
        :
        : "m" (gdt_ptr)
        : "eax"
    );
}

static inline uint8_t vga_entry_color(enum vga_color fg, enum vga_color bg)
// Bit:     | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
// Content: |   Background  |   Foreground  |
{
	return fg | bg << 4;
}

static inline uint16_t vga_entry(unsigned char uc, uint8_t color)
// Byte 1: ASCII character (e.g., 'A' = 0x41)
// Byte 2: Color attribute (from vga_entry_color)
{
	return (uint16_t) uc | (uint16_t) color << 8;
}

/* I/O port functions for VGA cursor control */
static inline void outb(uint16_t port, uint8_t val)
{
	asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
	uint8_t ret;
	asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
	return ret;
}

/* Serial port configuration */
#define SERIAL_COM1_BASE                0x3F8

#define SERIAL_DATA_PORT(base)          (base)
#define SERIAL_FIFO_COMMAND_PORT(base)  (base + 2)
#define SERIAL_LINE_COMMAND_PORT(base)  (base + 3)
#define SERIAL_MODEM_COMMAND_PORT(base) (base + 4)
#define SERIAL_LINE_STATUS_PORT(base)   (base + 5)

#define SERIAL_LINE_ENABLE_DLAB         0x80

/** serial_configure_baud_rate:
 * Sets the speed of the data being sent. The default speed of a serial
 * port is 115200 bits/s. The argument is a divisor of that number, hence
 * the resulting speed becomes (115200 / divisor) bits/s.
 *
 * @param com The COM port to configure
 * @param divisor The divisor
 */
void serial_configure_baud_rate(unsigned short com, unsigned short divisor)
{
	outb(SERIAL_LINE_COMMAND_PORT(com), SERIAL_LINE_ENABLE_DLAB);
	outb(SERIAL_DATA_PORT(com), (divisor >> 8) & 0x00FF);
	outb(SERIAL_DATA_PORT(com), divisor & 0x00FF);
}

/** serial_configure_line:
 * Configures the line of the given serial port. The port is set to have a
 * data length of 8 bits, no parity bits, one stop bit and break control
 * disabled.
 *
 * @param com The serial port to configure
 */
void serial_configure_line(unsigned short com)
{
	/* Bit:     | 7 | 6 | 5 4 3 | 2 | 1 0 |
	 * Content: | d | b | prty  | s | dl  |
	 * Value:   | 0 | 0 | 0 0 0 | 0 | 1 1 | = 0x03
	 */
	outb(SERIAL_LINE_COMMAND_PORT(com), 0x03);
}

void serial_configure_buffers(unsigned short com)
{
	/* Bit:     | 7 6 | 5  | 4 | 3   | 2   | 1   | 0 |
	 * Content: | lvl | bs | r | dma | clt | clr | e |
	 * Value:   | 1 1 | 0  | 0 | 0   | 1   | 1   | 1 | = 0xC7
	 */
	outb(SERIAL_FIFO_COMMAND_PORT(com), 0xC7);
}

void serial_configure_modem(unsigned short com)
{
	/* Bit:     | 7 | 6 | 5  | 4  | 3   | 2   | 1   | 0   |
	 * Content: | r | r | af | lb | ao2 | ao1 | rts | dtr |
	 * Value:   | 0 | 0 | 0  | 0  | 0   | 0   | 1   | 1   | = 0x03
	 */
	outb(SERIAL_MODEM_COMMAND_PORT(com), 0x03);
}

/** serial_is_transmit_fifo_empty:
 * Checks whether the transmit FIFO queue is empty or not for the given COM
 * port.
 *
 * @param com The COM port
 * @return 0 if the transmit FIFO queue is not empty
 *         1 if the transmit FIFO queue is empty
 */
int serial_is_transmit_fifo_empty(unsigned int com)
{
	/* 0x20 = 0010 0000 */
	return inb(SERIAL_LINE_STATUS_PORT(com)) & 0x20;
}

void serial_configure(unsigned short com)
{
	serial_configure_baud_rate(com, 3);  /* 115200 / 3 = 38400 baud */
	serial_configure_line(com);
	serial_configure_buffers(com);
	serial_configure_modem(com);
}

void serial_write_char(unsigned short com, char c)
{
	while (serial_is_transmit_fifo_empty(com) == 0);
	outb(SERIAL_DATA_PORT(com), c);
}

void serial_write(unsigned short com, const char* data)
{
	int i = 0;
	while (data[i] != '\0') {
		serial_write_char(com, data[i]);
		i++;
	}
}

/* Convenience functions for COM1 */
void serial_write_string(const char* str)
{
	serial_write(SERIAL_COM1_BASE, str);
}

void serial_log(const char* level, const char* message)
{
	serial_write_string("[");
	serial_write_string(level);
	serial_write_string("] ");
	serial_write_string(message);
	serial_write_string("\n");
}

/* VGA cursor control */
/* shape of cursor line */
void enable_cursor(uint8_t cursor_start, uint8_t cursor_end)
{
	outb(0x3D4, 0x0A);
	outb(0x3D5, (inb(0x3D5) & 0xC0) | cursor_start);
	
	outb(0x3D4, 0x0B);
	outb(0x3D5, (inb(0x3D5) & 0xE0) | cursor_end);
}

void disable_cursor(void)
{
	outb(0x3D4, 0x0A);
	outb(0x3D5, 0x20);
}

void update_cursor(int x, int y)
{
	uint16_t pos = y * VGA_WIDTH + x;
	
	outb(0x3D4, 0x0F);
	outb(0x3D5, (uint8_t) (pos & 0xFF));
	outb(0x3D4, 0x0E);
	outb(0x3D5, (uint8_t) ((pos >> 8) & 0xFF));
}

uint16_t get_cursor_position(void)
{
	uint16_t pos = 0;
	outb(0x3D4, 0x0F);
	pos |= inb(0x3D5);
	outb(0x3D4, 0x0E);
	pos |= ((uint16_t)inb(0x3D5)) << 8;
	return pos;
}

/* Keyboard input functions */
#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

/* Keyboard scan codes for arrow keys */
#define KEY_UP    0x48
#define KEY_DOWN  0x50  
#define KEY_LEFT  0x4B
#define KEY_RIGHT 0x4D
#define KEY_ESC   0x01
#define KEY_ENTER 0x1C
#define KEY_SPACE 0x39
#define KEY_BACKSPACE 0x0E

/* Simple scan code to ASCII mapping (US QWERTY) */
static char scancode_to_ascii[] = {
    0,   0,   '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 0,   0,   // 0x00-0x0F
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 0,   0,   'a', 's', // 0x10-0x1F
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,   '\\', 'z', 'x', 'c', 'v', // 0x20-0x2F
    'b', 'n', 'm', ',', '.', '/', 0,   0,   0,   ' ', 0,   0,   0,   0,   0,   0    // 0x30-0x3F
};

uint8_t keyboard_read_scan_code(void)
{
	while (!(inb(KEYBOARD_STATUS_PORT) & 1)) {
		/* Wait for keyboard data */
	}
	return inb(KEYBOARD_DATA_PORT);
}

void handle_keyboard_input(void)
{
	uint8_t scan_code = keyboard_read_scan_code();
	
	/* Only handle key press events (scan codes < 0x80) */
	if (scan_code & 0x80) {
		return; /* Key release event, ignore */
	}
	
	switch (scan_code) {
		case KEY_UP:
			if (terminal_row > 0) {
				terminal_row--;
				update_cursor(terminal_column, terminal_row);
				serial_log("DEBUG", "Cursor moved UP");
			}
			break;
			
		case KEY_DOWN:
			if (terminal_row < VGA_HEIGHT - 1) {
				terminal_row++;
				update_cursor(terminal_column, terminal_row);
				serial_log("DEBUG", "Cursor moved DOWN");
			}
			break;
			
		case KEY_LEFT:
			if (terminal_column > 0) {
				terminal_column--;
				update_cursor(terminal_column, terminal_row);
				serial_log("DEBUG", "Cursor moved LEFT");
			}
			break;
			
		case KEY_RIGHT:
			if (terminal_column < VGA_WIDTH - 1) {
				terminal_column++;
				update_cursor(terminal_column, terminal_row);
				serial_log("DEBUG", "Cursor moved RIGHT");
			}
			break;
			
		case KEY_ESC:
			/* Clear screen and reset cursor */
			terminal_initialize();
			terminal_row = 0;
			terminal_column = 0;
			update_cursor(terminal_column, terminal_row);
			serial_log("INFO", "ESC key pressed - screen cleared");
			break;
			
		case KEY_ENTER:
			/* Handle Enter key - move to next line */
			terminal_putchar('\n');
			serial_log("DEBUG", "Enter pressed");
			break;
			
		case KEY_BACKSPACE:
			/* Handle Backspace - move cursor back and erase character */
			if (terminal_column > 0) {
				terminal_column--;
				terminal_putentryat(' ', terminal_color, terminal_column, terminal_row);
				update_cursor(terminal_column, terminal_row);
				serial_log("DEBUG", "Backspace pressed");
			}
			break;
			
		default:
			/* Handle regular typing */
			if (scan_code < sizeof(scancode_to_ascii)) {
				char ascii = scancode_to_ascii[scan_code];
				if (ascii != 0) {
					/* Valid character - display it */
					terminal_putchar(ascii);
					
					/* Log to serial for debugging */
					char debug_msg[32];
					debug_msg[0] = 'T';
					debug_msg[1] = 'y';
					debug_msg[2] = 'p';
					debug_msg[3] = 'e';
					debug_msg[4] = 'd';
					debug_msg[5] = ':';
					debug_msg[6] = ' ';
					debug_msg[7] = ascii;
					debug_msg[8] = '\0';
					serial_log("DEBUG", debug_msg);
				} else {
					/* Unknown scan code - log for debugging */
					serial_write_string("[DEBUG] Unknown scan code: 0x");
					char hex_chars[] = "0123456789ABCDEF";
					serial_write_char(SERIAL_COM1_BASE, hex_chars[(scan_code >> 4) & 0xF]);
					serial_write_char(SERIAL_COM1_BASE, hex_chars[scan_code & 0xF]);
					serial_write_string("\n");
				}
			}
			break;
	}
}

void terminal_initialize(void)
{
	uint16_t* buffer = (uint16_t*) VGA_MEMORY;
	uint8_t color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
	
	/* Clear the screen */
	for (size_t y = 0; y < VGA_HEIGHT; y++) {
		for (size_t x = 0; x < VGA_WIDTH; x++) {
			const size_t index = y * VGA_WIDTH + x;
			buffer[index] = vga_entry(' ', color);
		}
	}
}

void terminal_writestring(const char* data, uint8_t color, size_t row, size_t col)
{
	uint16_t* buffer = (uint16_t*) VGA_MEMORY;
	size_t datalen = 0;
	
	/* Calculate string length */
	while (data[datalen])
		datalen++;
	
	/* Write string to framebuffer */
	for (size_t i = 0; i < datalen; i++) {
		if (col + i < VGA_WIDTH && row < VGA_HEIGHT) {
			const size_t index = row * VGA_WIDTH + (col + i);
			buffer[index] = vga_entry(data[i], color);
		}
	}
}

void terminal_setcolor(uint8_t color)
{
	terminal_color = color;
}

void terminal_putentryat(char c, uint8_t color, size_t x, size_t y)
{
	const size_t index = y * VGA_WIDTH + x;
	terminal_buffer[index] = vga_entry(c, color);
}

void terminal_putchar(char c)
{
	if (c == '\n') {
		terminal_column = 0;
		if (++terminal_row == VGA_HEIGHT) {
			terminal_row = 0;
		}
	} else {
		terminal_putentryat(c, terminal_color, terminal_column, terminal_row);
		if (++terminal_column == VGA_WIDTH) {
			terminal_column = 0;
			if (++terminal_row == VGA_HEIGHT) {
				terminal_row = 0;
			}
		}
	}
	/* Update cursor to current position */
	update_cursor(terminal_column, terminal_row);
}

void terminal_write(const char* data, size_t size)
{
	for (size_t i = 0; i < size; i++)
		terminal_putchar(data[i]);
}

void terminal_writestring_new(const char* data)
{
	size_t datalen = 0;
	while (data[datalen])
		datalen++;
	terminal_write(data, datalen);
}

void kernel_main(void)
{
	/* Initialize GDT (Global Descriptor Table) */
	gdt_init();
	
	/* Initialize serial port for debugging */
	serial_configure(SERIAL_COM1_BASE);
	serial_log("INFO", "Serial port initialized");
	serial_log("INFO", "GDT initialized and segment registers loaded");
	
	/* Initialize the terminal (clear screen) */
	terminal_initialize();
	serial_log("INFO", "Terminal initialized");
	
	/* Initialize terminal state */
	terminal_row = 0;
	terminal_column = 0;
	terminal_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
	terminal_buffer = (uint16_t*) VGA_MEMORY;
	
	/* Enable cursor */
	enable_cursor(14, 15);
	serial_log("INFO", "Cursor enabled");
	
	/* Write instructions */
	terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK));
	terminal_writestring_new("Yotco OS\n");
	
	/* Set initial cursor position */
	terminal_row = 0;
	terminal_column = 0;
	update_cursor(terminal_column, terminal_row);
	
	
	/* Interactive cursor control loop */
	while (1) {
		handle_keyboard_input();
	}
}