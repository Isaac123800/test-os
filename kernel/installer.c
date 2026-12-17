#include "installer.h"
#include "terminal.h"
#include "keyboard.h"

static void draw_screen(void)
{
    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_clear();

    terminal_write("test-os Setup                                      Version 0.9\n");
    terminal_write("================================================================================\n\n\n");

    terminal_write("                         Welcome to test-os Setup!\n\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("  This program will install test-os on your computer.\n\n");
    terminal_write("  Before continuing, make sure you have selected the correct disk.\n\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("  Press ENTER to continue.\n");
    terminal_write("  Press ESC to exit Setup.\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("================================================================================\n");
    terminal_write("F1 Help                                                   test-os Installation\n");
}

void installer_run(void)
{
    draw_screen();

    while (1)
    {
        char key = keyboard_getchar();

        if (key == '\n')
        {
            terminal_clear();
            terminal_write("Installation wizard is starting...\n");
            terminal_write("Disk installation will be added next.\n");
            return;
        }

        if (key == 27)
        {
            terminal_clear();
            terminal_write("Setup exited.\n");
            return;
        }
    }
}
