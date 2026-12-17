#include "terminal.h"

void kernel_main(void)
{
    terminal_initialize();

    terminal_write("Welcome to test-os!\n");
    terminal_write("Experimental operating system.\n");
    terminal_write("\n");
    terminal_write("test-os> ");

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}
