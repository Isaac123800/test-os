#include "terminal.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25

static unsigned short* const VGA_MEMORY =
    (unsigned short*) 0xB8000;

static unsigned int terminal_row;
static unsigned int terminal_column;

static unsigned char terminal_color = 0x07;

void terminal_clear(void)
{
    for (unsigned int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
    {
        VGA_MEMORY[i] = (unsigned short)' ' |
                        ((unsigned short)terminal_color << 8);
    }

    terminal_row = 0;
    terminal_column = 0;
}

void terminal_initialize(void)
{
    terminal_clear();
}

void terminal_putchar(char c)
{
    if (c == '\n')
    {
        terminal_column = 0;
        terminal_row++;
    }
    else
    {
        VGA_MEMORY[terminal_row * VGA_WIDTH +
                   terminal_column] =
            (unsigned short)c |
            ((unsigned short)terminal_color << 8);

        terminal_column++;
    }

    if (terminal_column >= VGA_WIDTH)
    {
        terminal_column = 0;
        terminal_row++;
    }

    if (terminal_row >= VGA_HEIGHT)
    {
        terminal_clear();
    }
}

void terminal_write(const char* data)
{
    for (unsigned int i = 0; data[i] != '\0'; i++)
    {
        terminal_putchar(data[i]);
    }
}
