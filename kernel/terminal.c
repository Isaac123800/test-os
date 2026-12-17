
#include "terminal.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((unsigned short*)0xB8000)

static unsigned int terminal_row;
static unsigned int terminal_column;
static unsigned char terminal_color;

static unsigned char make_color(unsigned char foreground,
                                unsigned char background)
{
    return foreground | (background << 4);
}

static unsigned short make_entry(char c, unsigned char color)
{
    return (unsigned short)c | ((unsigned short)color << 8);
}

void terminal_set_color(unsigned char foreground,
                        unsigned char background)
{
    terminal_color = make_color(foreground, background);
}

void terminal_clear(void)
{
    unsigned short blank = make_entry(' ', terminal_color);

    for (unsigned int y = 0; y < VGA_HEIGHT; y++)
    {
        for (unsigned int x = 0; x < VGA_WIDTH; x++)
        {
            VGA_MEMORY[y * VGA_WIDTH + x] = blank;
        }
    }

    terminal_row = 0;
    terminal_column = 0;
}

static void terminal_scroll(void)
{
    for (unsigned int y = 1; y < VGA_HEIGHT; y++)
    {
        for (unsigned int x = 0; x < VGA_WIDTH; x++)
        {
            VGA_MEMORY[(y - 1) * VGA_WIDTH + x] =
                VGA_MEMORY[y * VGA_WIDTH + x];
        }
    }

    unsigned short blank = make_entry(' ', terminal_color);

    for (unsigned int x = 0; x < VGA_WIDTH; x++)
    {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = blank;
    }

    terminal_row = VGA_HEIGHT - 1;
}

void terminal_putchar(char c)
{
    if (c == '\n')
    {
        terminal_column = 0;
        terminal_row++;
    }
    else if (c == '\b')
    {
        if (terminal_column > 0)
        {
            terminal_column--;
            VGA_MEMORY[terminal_row * VGA_WIDTH +
                       terminal_column] =
                make_entry(' ', terminal_color);
        }
    }
    else
    {
        VGA_MEMORY[terminal_row * VGA_WIDTH +
                   terminal_column] =
            make_entry(c, terminal_color);

        terminal_column++;

        if (terminal_column >= VGA_WIDTH)
        {
            terminal_column = 0;
            terminal_row++;
        }
    }

    if (terminal_row >= VGA_HEIGHT)
        terminal_scroll();
}

void terminal_write(const char* data)
{
    for (unsigned int i = 0; data[i] != '\0'; i++)
        terminal_putchar(data[i]);
}

void terminal_initialize(void)
{
    terminal_row = 0;
    terminal_column = 0;

    terminal_set_color(VGA_COLOR_LIGHT_GREY,
                       VGA_COLOR_BLACK);

    terminal_clear();
}
