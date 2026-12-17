#include "keyboard.h"

#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

static inline unsigned char inb(unsigned short port)
{
    unsigned char result;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(result)
        : "Nd"(port)
    );

    return result;
}

char keyboard_getchar(void)
{
    static const char scancode_map[128] = {
        0, 27, '1', '2', '3', '4', '5', '6',
        '7', '8', '9', '0', '-', '=', '\b', '\t',
        'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
        'o', 'p', '[', ']', '\n', 0, 'a', 's',
        'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',
        '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
        'b', 'n', 'm', ',', '.', '/', 0, '*',
        0, ' '
    };

    // Wait for keyboard input using polling
    while (!(inb(KEYBOARD_STATUS_PORT) & 1))
    {
        __asm__ volatile ("pause");
    }

    unsigned char scancode = inb(KEYBOARD_DATA_PORT);

    // Ignore key-release events
    if (scancode & 0x80)
        return 0;

    return scancode_map[scancode];
}
