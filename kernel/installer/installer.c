#include "installer.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"
#include "mbr.h"
#include "filesystem/testfs.h"

extern const unsigned char _binary_installed_kernel_bin_start[];
extern const unsigned char _binary_installed_kernel_bin_end[];
extern const unsigned char _binary_bootloader_combined_bin_start[];
extern const unsigned char _binary_bootloader_combined_bin_end[];

static unsigned int selected_partition;
static unsigned int selected_start;
static unsigned int selected_size;

static void print_number(unsigned int n)
{
    char b[11];
    int i = 0;

    if (!n)
    {
        terminal_putchar('0');
        return;
    }

    while (n)
    {
        b[i++] = '0' + n % 10;
        n /= 10;
    }

    while (i)
        terminal_putchar(b[--i]);
}

static unsigned int read_u32(const unsigned char* p)
{
    return (unsigned int)p[0]
         | ((unsigned int)p[1] << 8)
         | ((unsigned int)p[2] << 16)
         | ((unsigned int)p[3] << 24);
}

static void header(void)
{
    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_clear();
    terminal_write("test-os Setup                                      Version 1.0\n");
    terminal_write("================================================================================\n\n");
}

static int confirm(const char* message)
{
    header();
    terminal_write(message);
    terminal_write("\n\nPress Y to continue, N or ESC to cancel.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'y' || key == 'Y')
            return 1;

        if (key == 'n' || key == 'N' || key == 27)
            return 0;
    }
}

static int select_disk(void)
{
    char model[41];
    unsigned int sectors = 0;
    int detected = disk_identify(model, &sectors);

    header();
    terminal_write("Select Installation Disk\n\n");

    if (!detected)
    {
        terminal_write("No compatible IDE disk detected.\n");
        keyboard_getchar();
        return 0;
    }

    terminal_write("Disk 0: ");
    terminal_write(model);
    terminal_putchar('\n');

    terminal_write("Capacity: ");
    print_number(sectors / 2048);
    terminal_write(" MB approximately\n");
    terminal_write("Interface: Primary IDE Master\n\n");

    terminal_write("Press ENTER to confirm or ESC to cancel.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == '\n')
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
    unsigned int count = 0;

    if (!mbr_read(data))
        return 0;

    for (unsigned int i = 0; i < 4; i++)
    {
        unsigned char* entry = bytes + 446 + i * 16;
        unsigned int start = read_u32(entry + 8);
        unsigned int size = read_u32(entry + 12);

        if (entry[4] && size)
        {
            starts[count] = start;
            sizes[count] = size;
            count++;
        }
    }

    if (!count)
    {
        header();
        terminal_write("No partitions found.\n");
        keyboard_getchar();
        return 0;
    }

    if (selected_partition >= count)
        selected_partition = 0;

    header();
    terminal_write("Select Installation Partition\n\n");

    for (unsigned int i = 0; i < count; i++)
    {
        terminal_write(i == selected_partition ? "> " : "  ");
        terminal_write("Partition ");
        print_number(i + 1);
        terminal_write("  Start LBA: ");
        print_number(starts[i]);
        terminal_write("  Size: ");
        print_number(sizes[i] / 2048);
        terminal_write(" MB\n");
    }

    terminal_write("\nW/S: Select  ENTER: Confirm  ESC: Cancel\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'w' || key == 'W')
        {
            if (selected_partition)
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
    header();

    terminal_write("Confirm Formatting\n\n");
    terminal_write("Partition: ");
    print_number(selected_partition + 1);
    terminal_write("\nStart LBA: ");
    print_number(selected_start);
    terminal_write("\nSize: ");
    print_number(selected_size);
    terminal_write(" sectors\n\n");

    terminal_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLUE);
    terminal_write("WARNING: ALL DATA ON THIS PARTITION WILL BE ERASED!\n");

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\nPress Y to format or N to cancel.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == 'y' || key == 'Y')
            return 1;

        if (key == 'n' || key == 'N' || key == 27)
            return 0;
    }
}

static int install_bootloader(void)
{
    const unsigned char* bootloader =
        _binary_bootloader_combined_bin_start;

    unsigned int bootloader_size =
        (unsigned int)(_binary_bootloader_combined_bin_end -
                       _binary_bootloader_combined_bin_start);

    unsigned short sector[256];
    unsigned char* bytes = (unsigned char*)sector;

    unsigned int i;
    unsigned int j;

    if (bootloader_size != 8704)
    {
        terminal_write("Invalid embedded bootloader size.\n");
        return 0;
    }

    if (bootloader[510] != 0x55 ||
        bootloader[511] != 0xAA)
    {
        terminal_write("Invalid bootloader signature.\n");
        return 0;
    }

    if (selected_start < 17)
    {
        terminal_write("Partition overlaps bootloader area.\n");
        return 0;
    }

    terminal_write("Installing BIOS bootloader...\n");

    /* Write the 16 payload sectors before activating the MBR. */
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 512; j++)
        {
            bytes[j] = bootloader[512 + i * 512 + j];
        }

        if (!disk_write_sector(i + 1, sector))
        {
            terminal_write("Bootloader payload write failed at LBA ");
            print_number(i + 1);
            terminal_putchar('\n');
            return 0;
        }
    }

    /* Preserve the existing partition table and MBR signature. */
    if (!disk_read_sector(0, sector))
    {
        terminal_write("Could not read existing MBR.\n");
        return 0;
    }

    if (sector[255] != 0xAA55)
    {
        terminal_write("Existing MBR signature is invalid.\n");
        return 0;
    }

    /* Replace only the 446-byte boot-code area. */
    for (j = 0; j < 446; j++)
    {
        bytes[j] = bootloader[j];
    }

    if (!disk_write_sector(0, sector))
    {
        terminal_write("Could not write boot sector.\n");
        return 0;
    }

    terminal_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLUE);
    terminal_write("BIOS bootloader installed successfully!\n");
    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);

    return 1;
}

static void format_partition(void)
{
    header();
    terminal_write("Formatting partition with testFS...\n\n");

    int result = testfs_format(selected_start, selected_size);

    if (result != 0)
    {
        terminal_write("Formatting failed. Error: ");
        print_number((unsigned int)-result);
        terminal_putchar('\n');
        keyboard_getchar();
        return;
    }

    terminal_write("Formatting completed.\n");
    terminal_write("Installing KERNEL.BIN...\n\n");

    unsigned int kernel_size =
        (unsigned int)(_binary_installed_kernel_bin_end -
                       _binary_installed_kernel_bin_start);

    result = testfs_write_file(
        "KERNEL.BIN",
        _binary_installed_kernel_bin_start,
        kernel_size
    );

    if (result != 0)
    {
        terminal_write("Kernel installation failed. Error: ");
        print_number((unsigned int)-result);
    }
    else
    {
        terminal_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLUE);
        terminal_write("KERNEL.BIN installed successfully!\n");
        terminal_write("Kernel size: ");
        print_number(kernel_size);
        terminal_write(" bytes\n");

        terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        install_bootloader();
    }

    terminal_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    terminal_write("\nPress any key to continue.\n");
    keyboard_getchar();
}

void installer_run(void)
{
    selected_partition = 0;
    selected_start = 0;
    selected_size = 0;

    header();
    terminal_write("Welcome to test-os Setup!\n\n");
    terminal_write("This installer prepares a partition for test-os.\n");
    terminal_write("Press ENTER to begin or ESC to exit.\n");

    while (1)
    {
        char key = keyboard_getchar();

        if (key == '\n')
            break;

        if (key == 27)
            return;
    }

    if (!select_disk())
        return;

    while (1)
    {
        int result = select_partition();

        if (result == 2)
            continue;

        if (result != 1)
            return;

        if (confirm_format())
            format_partition();

        break;
    }

    header();
    terminal_write("Setup finished.\n");
    terminal_write("OS file installation is the next stage.\n");
    keyboard_getchar();
}
