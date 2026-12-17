#include "shell.h"
#include "terminal.h"
#include "keyboard.h"
#include "disk.h"

#define COMMAND_SIZE 128

static char command[COMMAND_SIZE];

static int is_space(char c)
{
    return c == ' ' || c == '\t';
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

    if (start[0] == 'H' && start[1] == 'E' &&
        start[2] == 'L' && start[3] == 'P' &&
        start[4] == '\0')
    {
        terminal_write("Available commands:\n");
        terminal_write("HELP     - Show commands\n");
        terminal_write("VER      - Show version\n");
        terminal_write("CLS      - Clear screen\n");
        terminal_write("ECHO     - Display text\n");
        terminal_write("ABOUT    - About test-os\n");
        terminal_write("CREDITS  - Show creators\n");
        terminal_write("DISKINFO - Detect IDE disk\n");
    }
    else if (start[0] == 'V' && start[1] == 'E' &&
             start[2] == 'R' && start[3] == '\0')
    {
        terminal_write("test-os version 0.6\n");
    }
    else if (start[0] == 'C' && start[1] == 'L' &&
             start[2] == 'S' && start[3] == '\0')
    {
        terminal_clear();
    }
    else if (start[0] == 'E' && start[1] == 'C' &&
             start[2] == 'H' && start[3] == 'O' &&
             start[4] == '\0')
    {
        terminal_write(args);
        terminal_putchar('\n');
    }
    else if (start[0] == 'A' && start[1] == 'B' &&
             start[2] == 'O' && start[3] == 'U' &&
             start[4] == 'T' && start[5] == '\0')
    {
        terminal_write("test-os is an experimental operating system.\n");
        terminal_write("It is a 32-bit x86 project.\n");
    }
    else if (start[0] == 'C' && start[1] == 'R' &&
             start[2] == 'E' && start[3] == 'D' &&
             start[4] == 'I' && start[5] == 'T' &&
             start[6] == 'S' && start[7] == '\0')
    {
        terminal_write("this test was made by:kirthis kirubaventhan and isaac polomski!\n");
    }
    else if (start[0] == 'D' && start[1] == 'I' &&
             start[2] == 'S' && start[3] == 'K' &&
             start[4] == 'I' && start[5] == 'N' &&
             start[6] == 'F' && start[7] == 'O' &&
             start[8] == '\0')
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
    else
    {
        terminal_write("Unknown command.\n");
    }
}

void shell_run(void)
{
    unsigned int position = 0;

    terminal_write("test-os> ");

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
