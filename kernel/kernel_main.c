#include "terminal.h"
#include "../include/blockdev.h"
#include "shell.h"

void kernel_main(void)
{
    terminal_initialize();

    terminal_write("Welcome to test-os!\n");
    terminal_write("Experimental operating system.\n");
    terminal_write("Version 0.8\n");
    terminal_write("Type HELP for commands.\n\n");

    blockdev_init();

    shell_run();

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}
