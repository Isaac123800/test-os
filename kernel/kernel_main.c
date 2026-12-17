
#include "terminal.h"
#include "keyboard.h"

#define COMMAND_SIZE 128

static char command[COMMAND_SIZE];

static void uppercase(char* str)
{
    for (int i = 0; str[i] != '\0'; i++)
    {
        if (str[i] >= 'a' && str[i] <= 'z')
            str[i] -= 32;
    }
}

static void execute_command(char* cmd)
{
    uppercase(cmd);

    if (cmd[0] == '\0')
        return;

    if (cmd[0] == 'H' && cmd[1] == 'E' &&
        cmd[2] == 'L' && cmd[3] == 'P' && cmd[4] == '\0')
    {
        terminal_write("Available commands:\n");
        terminal_write("HELP - Show commands\n");
        terminal_write("VER  - Show version\n");
        terminal_write("CLS  - Clear screen\n");
    }
    else if (cmd[0] == 'V' && cmd[1] == 'E' &&
             cmd[2] == 'R' && cmd[3] == '\0')
    {
        terminal_write("test-os version 0.3\n");
    }
    else if (cmd[0] == 'C' && cmd[1] == 'L' &&
             cmd[2] == 'S' && cmd[3] == '\0')
    {
        terminal_clear();
    }
    else
    {
        terminal_write("Unknown command.\n");
    }
}

void kernel_main(void)
{
    terminal_initialize();

    terminal_write("Welcome to test-os!\n");
    terminal_write("Experimental operating system.\n");
    terminal_write("Type HELP for commands.\n\n");

    terminal_write("test-os> ");

    unsigned int position = 0;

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
