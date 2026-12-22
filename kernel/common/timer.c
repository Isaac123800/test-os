#include "timer.h"

#define PIT_CHANNEL_2 0x42
#define PIT_COMMAND   0x43
#define SPEAKER_PORT  0x61

#define PIT_FREQUENCY 1193182U

static unsigned char original_speaker_state;
static int timer_ready;

static inline void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static inline unsigned char inb(unsigned short port)
{
    unsigned char value;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

void timer_initialize(void)
{
    original_speaker_state = inb(SPEAKER_PORT);

    /*
       Enable PIT channel 2 while disabling the speaker.
       Preserve the other control bits.
    */
    outb(
        SPEAKER_PORT,
        (original_speaker_state & 0xFC) | 0x01
    );

    timer_ready = 1;
}

static void timer_wait_chunk(unsigned int milliseconds)
{
    unsigned int count =
        (PIT_FREQUENCY / 1000U) * milliseconds;

    if (count == 0)
        count = 1;

    if (count > 65535U)
        count = 65535U;

    /*
       Channel 2, access low/high bytes,
       mode 0, binary counting.
    */
    outb(PIT_COMMAND, 0xB0);

    outb(PIT_CHANNEL_2, (unsigned char)count);
    outb(PIT_CHANNEL_2, (unsigned char)(count >> 8));

    /*
       Wait for the channel 2 output to go high.
       Bit 5 of port 0x61 is the output state.
    */
    while (!(inb(SPEAKER_PORT) & 0x20))
    {
        __asm__ volatile ("pause");
    }
}

void timer_wait_ms(unsigned int milliseconds)
{
    if (!timer_ready)
        timer_initialize();

    while (milliseconds > 0)
    {
        unsigned int chunk = milliseconds;

        if (chunk > 50)
            chunk = 50;

        timer_wait_chunk(chunk);

        milliseconds -= chunk;
    }
}
