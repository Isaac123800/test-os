#include "disk.h"

#define ATA_DATA       0x1F0
#define ATA_ERROR      0x1F1
#define ATA_SECCOUNT   0x1F2
#define ATA_LBA_LOW    0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HIGH   0x1F5
#define ATA_DRIVE      0x1F6
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7

#define ATA_IDENTIFY   0xEC
#define ATA_BSY        0x80
#define ATA_DRQ        0x08
#define ATA_ERR        0x01
#define ATA_DF         0x20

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

static inline unsigned short inw(unsigned short port)
{
    unsigned short value;

    __asm__ volatile (
        "inw %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

static void ata_delay(void)
{
    for (int i = 0; i < 4; i++)
        inb(0x3F6);
}

int disk_identify(char* model, unsigned int* sectors)
{
    unsigned short identify[256];

    outb(ATA_DRIVE, 0xA0);
    ata_delay();

    if (inb(ATA_STATUS) == 0)
        return 0;

    outb(ATA_SECCOUNT, 0);
    outb(ATA_LBA_LOW, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HIGH, 0);

    outb(ATA_COMMAND, ATA_IDENTIFY);

    unsigned char status = inb(ATA_STATUS);

    if (status == 0)
        return 0;

    unsigned int timeout = 1000000;

    while ((status & ATA_BSY) && timeout--)
        status = inb(ATA_STATUS);

    if (timeout == 0)
        return 0;

    if (status & (ATA_ERR | ATA_DF))
        return 0;

    if (inb(ATA_LBA_MID) != 0 ||
        inb(ATA_LBA_HIGH) != 0)
        return 0;

    timeout = 1000000;

    while (!(status & ATA_DRQ) && timeout--)
    {
        status = inb(ATA_STATUS);

        if (status & (ATA_ERR | ATA_DF))
            return 0;
    }

    if (timeout == 0)
        return 0;

    for (int i = 0; i < 256; i++)
        identify[i] = inw(ATA_DATA);

    for (int i = 0; i < 20; i++)
    {
        model[i * 2] = identify[27 + i] >> 8;
        model[i * 2 + 1] = identify[27 + i] & 0xFF;
    }

    model[40] = '\0';

    for (int i = 39; i >= 0 && model[i] == ' '; i--)
        model[i] = '\0';

    *sectors =
        ((unsigned int)identify[61] << 16) |
        identify[60];

    return 1;
}
