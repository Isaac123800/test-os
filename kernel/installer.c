#include "installer.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"
#include "mbr.h"
#include "fat32.h"

static unsigned int selected_partition;
static unsigned int selected_start;
static unsigned int selected_size;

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

static int confirm_action(const char* message)
{
    setup_header();
    terminal_write(message);
    terminal_write("\n\n  Press Y to continue.\n");
    terminal_write("  Press N or ESC to cancel.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'y' || key == 'Y')
            return 1;

        if (key == 'n' || key == 'N' || key == 27)
            return 0;
    }
}

static int create_partition_if_needed(void)
{
    unsigned short data[256];
    unsigned char* bytes = (unsigned char*)data;

    char model[41];
    unsigned int sectors = 0;
    unsigned int free_slot = 0;
    unsigned int occupied = 0;

    if (!disk_identify(model, &sectors))
        return 0;

    if (!mbr_read(data))
    {
        if (!confirm_action(
            "No valid partition table was found.\n"
            "Setup can initialise a completely blank disk.\n"
            "Existing disk contents will not be overwritten."
        ))
            return 0;

        if (!mbr_initialize())
        {
            setup_header();
            terminal_write("Could not initialise the partition table.\n");
            terminal_write("The disk may contain existing data.\n");
            keyboard_getchar();
            return 0;
        }

        if (!mbr_read(data))
            return 0;
    }

    for (unsigned int i = 0; i < 4; i++)
    {
        unsigned char* entry = bytes + 446 + i * 16;
        int empty = 1;

        for (unsigned int j = 0; j < 16; j++)
        {
            if (entry[j] != 0)
            {
                empty = 0;
                break;
            }
        }

        if (!empty)
            occupied++;
        else if (free_slot == 0)
            free_slot = i + 1;
    }

    if (occupied != 0)
        return 1;

    if (sectors <= 2048U + 70000U)
    {
        setup_header();
        terminal_write("The disk is too small for this FAT32 formatter.\n");
        keyboard_getchar();
        return 0;
    }

    if (free_slot == 0)
        return 0;

    if (!confirm_action(
        "No existing partitions were found.\n"
        "Setup will create one primary FAT32 partition.\n"
        "It will use the disk space after the first 1 MiB."
    ))
        return 0;

    setup_header();
    terminal_write("Creating primary FAT32 partition...\n\n");

    if (!mbr_create_partition(
        free_slot,
        2048,
        sectors - 2048
    ))
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("Partition creation failed.\n");
        keyboard_getchar();
        return 0;
    }

    terminal_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLUE);
    terminal_write("Partition created successfully!\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("Press any key to continue.\n");
    keyboard_getchar();

    return 1;
}

static void draw_welcome(void)
{
    setup_header();

    terminal_write("                         Welcome to test-os Setup!\n\n");
    terminal_write("  This program will prepare a partition for test-os.\n\n");
    terminal_write("  Make sure you have selected the correct disk.\n\n");
    terminal_write("  Press ENTER to continue.\n");
    terminal_write("  Press ESC to exit Setup.\n");
}

static int select_disk(void)
{
    char model[41];
    unsigned int sectors = 0;

    int detected = disk_identify(model, &sectors);

    setup_header();
    terminal_write("                         Select Installation Disk\n\n");

    if (detected)
    {
        terminal_write("  > Disk 0: ");
        terminal_write(model);
        terminal_putchar('\n');

        terminal_write("    Capacity: ");
        print_number(sectors / 2048);
        terminal_write(" MB (approximately)\n\n");
        terminal_write("    Interface: Primary IDE Master\n");
    }
    else
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("  No compatible IDE disk detected.\n");
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\n  ENTER: Confirm disk\n");
    terminal_write("  ESC: Return to shell\n");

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
        return 0;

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

    if (selected_partition >= count)
        selected_partition = 0;

    setup_header();

    terminal_write("                         Select Installation Partition\n\n");
    terminal_write("  Partition       Type       Start LBA       Size\n");
    terminal_write("  ------------------------------------------------\n");

    for (unsigned int i = 0; i < count; i++)
    {
        terminal_set_color(
            i == selected_partition
                ? VGA_COLOR_WHITE
                : VGA_COLOR_LIGHT_GREY,
            VGA_COLOR_BLUE
        );

        terminal_write(i == selected_partition ? "  > " : "    ");
        terminal_write("Partition ");
        print_number(i + 1);
        terminal_write("    ");

        if (types[i] == 0x0C || types[i] == 0x0B)
            terminal_write("FAT32");
        else if (types[i] == 0x0E || types[i] == 0x06)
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
        terminal_write("\n  No usable partitions found.\n");
        keyboard_getchar();
        return 0;
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\n  W/S: Select partition\n");
    terminal_write("  ENTER: Confirm selection\n");
    terminal_write("  ESC: Return to disk selection\n");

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
            return 1;
        }

        if (key == 27)
            return 0;
    }
}

static int confirm_format(void)
{
    setup_header();

    terminal_write("                         Confirm Formatting\n\n");

    terminal_write("  Partition: ");
    print_number(selected_partition + 1);

    terminal_write("\n  Start LBA: ");
    print_number(selected_start);

    terminal_write("\n  Size: ");
    print_number(selected_size);
    terminal_write(" sectors\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
    terminal_write("  WARNING: Formatting erases partition data!\n\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("  Press Y to format.\n");
    terminal_write("  Press N or ESC to cancel.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'y' || key == 'Y')
            return 1;

        if (key == 'n' || key == 'N' || key == 27)
            return 0;
    }
}

static void format_selected_partition(void)
{
    unsigned int disk_sectors = disk_get_sector_count();

    setup_header();
    terminal_write("                         Formatting Partition\n\n");

    if (selected_start >= disk_sectors ||
        selected_size > disk_sectors - selected_start)
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("Invalid partition boundaries.\n");
        keyboard_getchar();
        return;
    }

    terminal_write("Creating FAT32 filesystem...\n\n");

    if (fat32_format(selected_start, selected_size))
    {
        terminal_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLUE);
        terminal_write("FAT32 formatting completed successfully!\n\n");

        terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        terminal_write("The partition is now formatted.\n");
        terminal_write("Kernel and bootloader installation are still pending.\n");
    }
    else
    {
        terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
        terminal_write("FAT32 formatting failed.\n");
        terminal_write("The partition may have been partially modified.\n");
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\nPress any key to return to Setup.\n");
    keyboard_getchar();
}

void installer_run(void)
{
    selected_partition = 0;
    selected_start = 0;
    selected_size = 0;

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

    if (!create_partition_if_needed())
        goto exit_setup;

    while (1)
    {
        int result = select_partition();

        if (result == 2)
            continue;

        if (result == 0)
            break;

        if (confirm_format())
            format_selected_partition();

        break;
    }

exit_setup:
    terminal_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    terminal_clear();
    terminal_write("Setup finished.\n");
}
