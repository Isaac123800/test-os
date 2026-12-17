#include "shell.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"
#include "tfs.h"
#include "mbr.h"
#include "installer.h"

#define COMMAND_SIZE 128
#define TFS_MAX_FILES 32

static char command[COMMAND_SIZE];
static char file_buffer[4097];

static int is_space(char c)
{
    return c == ' ' || c == '\t';
}

static int string_equal(const char* a, const char* b)
{
    unsigned int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
            return 0;

        i++;
    }

    return a[i] == b[i];
}

static void uppercase(char* str)
{
    for (int i = 0; str[i] != '\0'; i++)
    {
        if (str[i] >= 'a' && str[i] <= 'z')
            str[i] -= 32;
    }
}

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

static int parse_number(char** text, unsigned int* result)
{
    unsigned int value = 0;
    unsigned int digits = 0;

    while (is_space(**text))
        (*text)++;

    while (**text >= '0' && **text <= '9')
    {
        unsigned int digit = (unsigned int)(**text - '0');

        if (value > (0xFFFFFFFFU - digit) / 10)
            return 0;

        value = value * 10 + digit;
        (*text)++;
        digits++;
    }

    if (digits == 0)
        return 0;

    *result = value;
    return 1;
}

static void command_help(void)
{
    terminal_write("Available commands:\n");
    terminal_write("HELP       - Show commands\n");
    terminal_write("VER        - Show version\n");
    terminal_write("CLS        - Clear screen\n");
    terminal_write("ECHO       - Display text\n");
    terminal_write("ABOUT      - About test-os\n");
    terminal_write("CREDITS    - Show creators\n");
    terminal_write("INSTALL    - Start test-os Setup\n");
    terminal_write("DISKINFO   - Detect IDE disk\n");
    terminal_write("DISK 0     - Select primary IDE disk\n");
    terminal_write("PARTINFO   - Show partition table\n");
    terminal_write("PARTINIT YES - Initialise MBR\n");
    terminal_write("PARTCREATE - Create a partition\n");
    terminal_write("DIR        - List TFS files\n");
    terminal_write("CREATE     - Create a file\n");
    terminal_write("READ       - Read a file\n");
    terminal_write("DELETE     - Delete a file\n");
}

static void command_diskinfo(void)
{
    char model[41];
    unsigned int sectors = 0;

    terminal_write("Detecting primary IDE disk...\n");

    if (disk_identify(model, &sectors))
    {
        terminal_write("Disk detected!\n");
        terminal_write("Model: ");
        terminal_write(model);
        terminal_putchar('\n');

        terminal_write("Sectors: ");
        print_number(sectors);
        terminal_putchar('\n');

        terminal_write("Capacity: ");
        print_number(sectors / 2048);
        terminal_write(" MB (approximately)\n");
    }
    else
    {
        terminal_write("No compatible IDE disk detected.\n");
    }
}

static void command_partinfo(void)
{
    unsigned short data[256];
    unsigned char* bytes = (unsigned char*)data;

    terminal_write("Reading MBR...\n");

    if (!mbr_read(data))
    {
        terminal_write("No valid MBR found.\n");
        return;
    }

    terminal_write("MBR signature: valid\n\n");

    for (unsigned int i = 0; i < 4; i++)
    {
        unsigned char* entry = bytes + 446 + i * 16;

        unsigned int start =
            (unsigned int)entry[8] |
            ((unsigned int)entry[9] << 8) |
            ((unsigned int)entry[10] << 16) |
            ((unsigned int)entry[11] << 24);

        unsigned int size =
            (unsigned int)entry[12] |
            ((unsigned int)entry[13] << 8) |
            ((unsigned int)entry[14] << 16) |
            ((unsigned int)entry[15] << 24);

        terminal_write("Partition ");
        print_number(i + 1);
        terminal_write(": ");

        if (entry[4] == 0 && size == 0)
        {
            terminal_write("Empty\n");
            continue;
        }

        terminal_write("Type ");
        print_number(entry[4]);

        terminal_write(", Start ");
        print_number(start);

        terminal_write(", Sectors ");
        print_number(size);

        terminal_putchar('\n');
    }
}

static void command_partinit(const char* args)
{
    if (!string_equal(args, "YES"))
    {
        terminal_write("This will initialise the MBR.\n");
        terminal_write("Type PARTINIT YES to confirm.\n");
        return;
    }

    if (mbr_initialize())
        terminal_write("MBR initialised successfully.\n");
    else
        terminal_write("MBR initialisation failed or was unnecessary.\n");
}

static void command_partcreate(char* args)
{
    unsigned int number;
    unsigned int start;
    unsigned int size;

    if (!parse_number(&args, &number) ||
        !parse_number(&args, &start) ||
        !parse_number(&args, &size))
    {
        terminal_write("Usage: PARTCREATE number start length\n");
        return;
    }

    while (is_space(*args))
        args++;

    if (*args != '\0')
    {
        terminal_write("Too many arguments.\n");
        return;
    }

    if (number < 1 || number > 4)
    {
        terminal_write("Partition number must be 1-4.\n");
        return;
    }

    if (mbr_create_partition(number, start, size))
        terminal_write("Partition created successfully.\n");
    else
        terminal_write("Could not create partition.\n");
}

static void command_dir(void)
{
    char name[12];
    unsigned int size;
    unsigned int found = 0;

    if (!tfs_is_mounted())
    {
        terminal_write("TFS is not mounted.\n");
        return;
    }

    terminal_write("Directory of TFS:\n\n");

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        if (tfs_get_file_info(i, name, &size))
        {
            terminal_write(name);
            terminal_write("   ");
            print_number(size);
            terminal_write(" bytes\n");
            found++;
        }
    }

    if (found == 0)
        terminal_write("No files found.\n");

    terminal_write("\nFiles: ");
    print_number(found);
    terminal_putchar('\n');
}

static void command_create(char* args)
{
    char* name = args;

    if (*name == '\0')
    {
        terminal_write("Usage: CREATE filename contents\n");
        return;
    }

    while (*args != '\0' && !is_space(*args))
        args++;

    if (*args != '\0')
    {
        *args = '\0';
        args++;

        while (is_space(*args))
            args++;
    }

    if (!tfs_is_mounted())
    {
        terminal_write("TFS is not mounted.\n");
        return;
    }

    if (tfs_create_file(name, args))
        terminal_write("File created successfully.\n");
    else
        terminal_write("Could not create file.\n");
}

static void command_read(char* name)
{
    unsigned int size = 0;

    if (*name == '\0')
    {
        terminal_write("Usage: READ filename\n");
        return;
    }

    if (!tfs_is_mounted())
    {
        terminal_write("TFS is not mounted.\n");
        return;
    }

    if (tfs_read_file(name, file_buffer,
                      sizeof(file_buffer), &size))
    {
        terminal_write("File contents:\n");
        terminal_write(file_buffer);
        terminal_putchar('\n');
    }
    else
    {
        terminal_write("Could not read file.\n");
    }
}

static void command_delete(char* name)
{
    if (*name == '\0')
    {
        terminal_write("Usage: DELETE filename\n");
        return;
    }

    if (!tfs_is_mounted())
    {
        terminal_write("TFS is not mounted.\n");
        return;
    }

    if (tfs_delete_file(name))
        terminal_write("File deleted successfully.\n");
    else
        terminal_write("Could not delete file.\n");
}

static void execute_command(char* cmd)
{
    char* start = cmd;

    while (is_space(*start))
        start++;

    if (*start == '\0')
        return;

    char* args = start;

    while (*args != '\0' && !is_space(*args))
        args++;

    if (*args != '\0')
    {
        *args = '\0';
        args++;

        while (is_space(*args))
            args++;
    }

    uppercase(start);

    if (string_equal(start, "HELP"))
    {
        command_help();
    }
    else if (string_equal(start, "VER"))
    {
        terminal_write("test-os version 0.9\n");
    }
    else if (string_equal(start, "CLS"))
    {
        terminal_clear();
    }
    else if (string_equal(start, "ECHO"))
    {
        terminal_write(args);
        terminal_putchar('\n');
    }
    else if (string_equal(start, "ABOUT"))
    {
        terminal_write("test-os is an experimental operating system.\n");
        terminal_write("It is a 32-bit x86 project.\n");
    }
    else if (string_equal(start, "CREDITS"))
    {
        terminal_write("this test was made by:kirthis kirubaventhan and isaac polomski!\n");
    }
    else if (string_equal(start, "INSTALL"))
    {
        installer_run();

        terminal_set_color(VGA_COLOR_LIGHT_GREY,
                           VGA_COLOR_BLACK);
    }
    else if (string_equal(start, "DISKINFO"))
    {
        command_diskinfo();
    }
    else if (string_equal(start, "DISK"))
    {
        if (string_equal(args, "0"))
            terminal_write("Primary IDE disk selected.\n");
        else
            terminal_write("Only DISK 0 is supported.\n");
    }
    else if (string_equal(start, "PARTINFO"))
    {
        command_partinfo();
    }
    else if (string_equal(start, "PARTINIT"))
    {
        command_partinit(args);
    }
    else if (string_equal(start, "PARTCREATE"))
    {
        command_partcreate(args);
    }
    else if (string_equal(start, "FORMAT"))
    {
        terminal_write("FORMAT is temporarily disabled during installer development.\n");
    }
    else if (string_equal(start, "DIR"))
    {
        command_dir();
    }
    else if (string_equal(start, "CREATE"))
    {
        command_create(args);
    }
    else if (string_equal(start, "READ"))
    {
        command_read(args);
    }
    else if (string_equal(start, "DELETE"))
    {
        command_delete(args);
    }
    else
    {
        terminal_write("Unknown command.\n");
    }
}

void shell_run(void)
{
    unsigned int position = 0;

    char model[41];
    unsigned int sectors = 0;

    if (disk_identify(model, &sectors))
    {
        if (tfs_mount())
            terminal_write("TFS filesystem mounted.\n");
        else
            terminal_write("No TFS filesystem found.\n");
    }
    else
    {
        terminal_write("No IDE disk detected.\n");
    }

    terminal_write("\ntest-os> ");

    while (1)
    {
        char c = keyboard_getchar();

        if (c == 0)
            continue;

        if (c == '\n')
        {
            terminal_putchar('\n');

            command[position] = '\0';
            execute_command(command);

            position = 0;
            terminal_write("test-os> ");
        }
        else if (c == '\b')
        {
            if (position > 0)
            {
                position--;
                terminal_putchar('\b');
            }
        }
        else if (position < COMMAND_SIZE - 1 &&
                 c >= 32 && c <= 126)
        {
            command[position++] = c;
            terminal_putchar(c);
        }
    }
}
