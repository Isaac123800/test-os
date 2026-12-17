#include "installer.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"

static void print_number(unsigned int number)
{
    char buffer[11];
    int i = 0;

    if (number == 0)
    {
        terminal_putchar('0');
        return;
    }

    while (number > 0)
    {
        buffer[i++] = '0' + (number % 10);
        number /= 10;
    }

    while (i > 0)
        terminal_putchar(buffer[--i]);
}

static void draw_welcome(void)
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

static int select_disk(void)
{
    char model[41];
    unsigned int sectors = 0;

    int detected = disk_identify(model, &sectors);

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_clear();

    terminal_write("test-os Setup                                      Version 0.9\n");
    terminal_write("================================================================================\n\n");

    terminal_write("                         Select Installation Disk\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("  Select the disk where test-os will be installed.\n\n");

    if (detected)
    {
        terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);

        terminal_write("  > Disk 0: ");
        terminal_write(model);
        terminal_putchar('\n');

        terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);

        terminal_write("    Capacity: ");
        print_number(sectors / 2048);
        terminal_write(" MB (approximately)\n\n");

        terminal_write("    Interface: Primary IDE Master\n\n");
    }
    else
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("  No compatible IDE disk detected.\n\n");
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("  Press ENTER to confirm disk selection.\n");
    terminal_write("  Press ESC to return to the shell.\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("================================================================================\n");
    terminal_write("F1 Help                                                   test-os Installation\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == '\n' && detected)
            return 1;

        if (key == 27)
            return 0;
    }
}

void installer_run(void)
{
    draw_welcome();

    while (1)
    {
        char key = keyboard_getchar();

        if (key == '\n')
            break;

        if (key == 27)
        {
            terminal_clear();
            terminal_write("Setup exited.\n");
            return;
        }
    }

    if (select_disk())
    {
        terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        terminal_clear();

        terminal_write("test-os Setup                                      Version 0.9\n");
        terminal_write("================================================================================\n\n");

        terminal_write("                         Disk Selected!\n\n");

        terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
        terminal_write("  Installation disk 0 has been selected.\n\n");
        terminal_write("  Disk formatting and installation are not implemented yet.\n\n");

        terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        terminal_write("  Press any key to return to the shell.\n");

        keyboard_getchar();
    }

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    terminal_clear();
    terminal_write("Setup finished.\n");
}
