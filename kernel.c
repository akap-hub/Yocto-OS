#include "kernel.h"
#include "gdt.h"
#include "vga.h"
#include "idt.h"

/* Placeholder for serial and keyboard modules - keeping inline for now */
#include <stddef.h>
#include <stdint.h>

/* Serial port configuration */
#define SERIAL_COM1_BASE                0x3F8

#define SERIAL_DATA_PORT(base)          (base)
#define SERIAL_FIFO_COMMAND_PORT(base)  (base + 2)
#define SERIAL_LINE_COMMAND_PORT(base)  (base + 3)
#define SERIAL_MODEM_COMMAND_PORT(base) (base + 4)
#define SERIAL_LINE_STATUS_PORT(base)   (base + 5)

#define SERIAL_LINE_ENABLE_DLAB         0x80

void serial_configure_baud_rate(unsigned short com, unsigned short divisor)
{
    outb(SERIAL_LINE_COMMAND_PORT(com), SERIAL_LINE_ENABLE_DLAB);
    outb(SERIAL_DATA_PORT(com), (divisor >> 8) & 0x00FF);
    outb(SERIAL_DATA_PORT(com), divisor & 0x00FF);
}

void serial_configure_line(unsigned short com)
{
    outb(SERIAL_LINE_COMMAND_PORT(com), 0x03);
}

void serial_configure_buffers(unsigned short com)
{
    outb(SERIAL_FIFO_COMMAND_PORT(com), 0xC7);
}

void serial_configure_modem(unsigned short com)
{
    outb(SERIAL_MODEM_COMMAND_PORT(com), 0x03);
}

int serial_is_transmit_fifo_empty(unsigned int com)
{
    return inb(SERIAL_LINE_STATUS_PORT(com)) & 0x20;
}

void serial_configure(unsigned short com)
{
    serial_configure_baud_rate(com, 3);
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

/* Keyboard input functions */
#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

#define KEY_UP    0x48
#define KEY_DOWN  0x50  
#define KEY_LEFT  0x4B
#define KEY_RIGHT 0x4D
#define KEY_ESC   0x01
#define KEY_ENTER 0x1C
#define KEY_SPACE 0x39
#define KEY_BACKSPACE 0x0E

static char scancode_to_ascii[] = {
    0,   0,   '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', 0,   0,
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', 0,   0,   'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,   '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0,   0,   0,   ' ', 0,   0,   0,   0,   0,   0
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
    
    if (scan_code & 0x80) {
        return;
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
            terminal_initialize();
            terminal_row = 0;
            terminal_column = 0;
            update_cursor(terminal_column, terminal_row);
            serial_log("INFO", "ESC key pressed - screen cleared");
            break;
            
        case KEY_ENTER:
            terminal_putchar('\n');
            serial_log("DEBUG", "Enter pressed");
            break;
            
        case KEY_BACKSPACE:
            if (terminal_column > 0) {
                terminal_column--;
                terminal_putentryat(' ', terminal_color, terminal_column, terminal_row);
                update_cursor(terminal_column, terminal_row);
                serial_log("DEBUG", "Backspace pressed");
            }
            break;
            
        default:
            if (scan_code < sizeof(scancode_to_ascii)) {
                char ascii = scancode_to_ascii[scan_code];
                if (ascii != 0) {
                    terminal_putchar(ascii);
                    
                    char debug_msg[32];
                    debug_msg[0] = 'T'; debug_msg[1] = 'y'; debug_msg[2] = 'p';
                    debug_msg[3] = 'e'; debug_msg[4] = 'd'; debug_msg[5] = ':';
                    debug_msg[6] = ' '; debug_msg[7] = ascii; debug_msg[8] = '\0';
                    serial_log("DEBUG", debug_msg);
                } else {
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

void kernel_main(void)
{
    /* Initialize GDT (Global Descriptor Table) */
    gdt_init();
    
    /* Initialize IDT (Interrupt Descriptor Table) */
    idt_init();
    
    /* Initialize serial port for debugging */
    serial_configure(SERIAL_COM1_BASE);
    serial_log("INFO", "Serial port initialized");
    serial_log("INFO", "GDT initialized and segment registers loaded");
    serial_log("INFO", "IDT initialized and interrupt handlers set up");
    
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