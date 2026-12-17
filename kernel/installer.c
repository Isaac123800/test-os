#include "installer.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"
#include "mbr.h"

static unsigned int selected_partition;
static unsigned int selected_start;
static unsigned int selected_size;
static unsigned int selected_type;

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

static unsigned int read_u32(const unsigned char* p)
{
    return (unsigned int)p[0]
         | ((unsigned int)p[1] << 8)
         | ((unsigned int)p[2] << 16)
         | ((unsigned int)p[3] << 24);
}

static void setup_header(void)
{
    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_clear();

    terminal_write("test-os Setup                                      Version 0.9\n");
    terminal_write("================================================================================\n\n");
}

static void draw_welcome(void)
{
    setup_header();

    terminal_write("                         Welcome to test-os Setup!\n\n");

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

    setup_header();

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

static int select_partition(void)
{
    unsigned short data[256];
    unsigned char* bytes = (unsigned char*)data;

    unsigned int starts[4];
    unsigned int sizes[4];
    unsigned int types[4];
    unsigned int count = 0;

    if (!mbr_read(data))
    {
        setup_header();
        terminal_write("No valid partition table found.\n");
        terminal_write("Press any key to return.\n");
        keyboard_getchar();
        return 0;
    }

    for (unsigned int i = 0; i < 4; i++)
    {
        unsigned char* entry = bytes + 446 + i * 16;

        unsigned int start = read_u32(entry + 8);
        unsigned int size = read_u32(entry + 12);

        if (entry[4] != 0 && size != 0)
        {
            starts[count] = start;
            sizes[count] = size;
            types[count] = entry[4];
            count++;
        }
    }

    setup_header();

    terminal_write("                         Select Installation Partition\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("  Disk 0\n\n");

    terminal_write("  Partition       Type       Start LBA       Size\n");
    terminal_write("  ------------------------------------------------\n");

    for (unsigned int i = 0; i < count; i++)
    {
        if (i == selected_partition)
            terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        else
            terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);

        terminal_write(i == selected_partition ? "  > " : "    ");

        terminal_write("Partition ");
        print_number(i + 1);
        terminal_write("    ");

        if (types[i] == 0x0C)
            terminal_write("FAT32");
        else if (types[i] == 0x0E)
            terminal_write("FAT16");
        else
            terminal_write("Other");

        terminal_write("       ");
        print_number(starts[i]);

        terminal_write("       ");
        print_number(sizes[i] / 2048);
        terminal_write(" MB\n");
    }

    if (count == 0)
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("\n  No usable partitions found.\n");
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\n  W/S      Select partition\n");
    terminal_write("  ENTER    Confirm selection\n");
    terminal_write("  ESC      Return to disk selection\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("================================================================================\n");
    terminal_write("F1 Help                                                   test-os Installation\n");

    if (count == 0)
    {
        keyboard_getchar();
        return 0;
    }

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'w' || key == 'W')
        {
            if (selected_partition > 0)
                selected_partition--;

            return 2;
        }

        if (key == 's' || key == 'S')
        {
            if (selected_partition + 1 < count)
                selected_partition++;

            return 2;
        }

        if (key == '\n')
        {
            selected_start = starts[selected_partition];
            selected_size = sizes[selected_partition];
            selected_type = types[selected_partition];

            return 1;
        }

        if (key == 27)
            return 0;
    }
}

static int confirm_format(void)
{
    setup_header();

    terminal_write("                         Confirm Installation\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("  The following partition has been selected:\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);

    terminal_write("  Partition: ");
    print_number(selected_partition + 1);

    terminal_write("\n  Start LBA: ");
    print_number(selected_start);

    terminal_write("\n  Size: ");
    print_number(selected_size);
    terminal_write(" sectors (");
    print_number(selected_size / 2048);
    terminal_write(" MB)\n");

    terminal_write("  Filesystem target: FAT32\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
    terminal_write("  WARNING: Formatting will erase data on this partition.\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("  Press Y to confirm this installation target.\n");
    terminal_write("  Press N or ESC to cancel.\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("================================================================================\n");
    terminal_write("F1 Help                                                   test-os Installation\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'y' || key == 'Y')
            return 1;

        if (key == 'n' || key == 'N' || key == 27)
            return 0;
    }
}

static void show_not_ready(void)
{
    setup_header();

    terminal_write("                         Installation Not Started\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE);
    terminal_write("  Your installation target has been confirmed.\n\n");
    terminal_write("  The FAT32 formatter is not connected yet.\n");
    terminal_write("  No disk sectors have been changed by this confirmation.\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("  Press any key to return to Setup.\n");

    keyboard_getchar();
}

void installer_run(void)
{
    selected_partition = 0;
    selected_start = 0;
    selected_size = 0;
    selected_type = 0;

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

    if (!select_disk())
        goto exit_setup;

    while (1)
    {
        int result = select_partition();

        if (result == 2)
            continue;

        if (result == 0)
            break;

        if (result == 1)
        {
            if (confirm_format())
                show_not_ready();

            break;
        }
    }

exit_setup:
    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    terminal_clear();
    terminal_write("Setup finished.\n");
}
