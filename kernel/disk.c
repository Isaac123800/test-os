#include "disk.h"

#define ATA_DATA       0x1F0
#define ATA_SECCOUNT   0x1F2
#define ATA_LBA_LOW    0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HIGH   0x1F5
#define ATA_DRIVE      0x1F6
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7
#define ATA_CONTROL    0x3F6

#define ATA_IDENTIFY   0xEC
#define ATA_READ       0x20
#define ATA_WRITE      0x30
#define ATA_FLUSH      0xE7

#define ATA_BSY        0x80
#define ATA_DRQ        0x08
#define ATA_ERR        0x01
#define ATA_DF         0x20

#define ATA_LBA28_LIMIT 0x10000000U

static unsigned int disk_sectors;

static inline void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned char inb(unsigned short port)
{
    unsigned char value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline unsigned short inw(unsigned short port)
{
    unsigned short value;
    __asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outw(unsigned short port, unsigned short value)
{
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}

static void ata_delay(void)
{
    for (int i = 0; i < 4; i++)
        inb(ATA_CONTROL);
}

static int ata_wait(int require_drq)
{
    unsigned int timeout = 1000000;

    while (timeout--)
    {
        unsigned char status = inb(ATA_STATUS);

        if (status == 0 || status == 0xFF)
            return 0;

        if (status & (ATA_ERR | ATA_DF))
            return 0;

        if (!(status & ATA_BSY))
        {
            if (!require_drq || (status & ATA_DRQ))
                return 1;
        }
    }

    return 0;
}

static void ata_select(unsigned int lba)
{
    outb(ATA_DRIVE, 0xE0 | ((lba >> 24) & 0x0F));
    ata_delay();
}

unsigned int disk_get_sector_count(void)
{
    return disk_sectors;
}

int disk_identify(char* model, unsigned int* sectors)
{
    unsigned short identify[256];

    if (!model || !sectors)
        return 0;

    disk_sectors = 0;

    outb(ATA_DRIVE, 0xA0);
    ata_delay();

    if (inb(ATA_STATUS) == 0)
        return 0;

    outb(ATA_SECCOUNT, 0);
    outb(ATA_LBA_LOW, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HIGH, 0);
    outb(ATA_COMMAND, ATA_IDENTIFY);

    if (inb(ATA_STATUS) == 0)
        return 0;

    if (!ata_wait(1))
        return 0;

    if (inb(ATA_LBA_MID) != 0 ||
        inb(ATA_LBA_HIGH) != 0)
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

    disk_sectors =
        ((unsigned int)identify[61] << 16) |
        identify[60];

    if (disk_sectors > ATA_LBA28_LIMIT)
        disk_sectors = ATA_LBA28_LIMIT;

    *sectors = disk_sectors;

    return disk_sectors != 0;
}

int disk_read_sector(unsigned int lba, unsigned short* buffer)
{
    if (!buffer || lba >= disk_sectors ||
        lba >= ATA_LBA28_LIMIT)
        return 0;

    ata_select(lba);

    outb(ATA_SECCOUNT, 1);
    outb(ATA_LBA_LOW, lba & 0xFF);
    outb(ATA_LBA_MID, (lba >> 8) & 0xFF);
    outb(ATA_LBA_HIGH, (lba >> 16) & 0xFF);

    outb(ATA_COMMAND, ATA_READ);

    if (!ata_wait(1))
        return 0;

    for (int i = 0; i < 256; i++)
        buffer[i] = inw(ATA_DATA);

    return 1;
}

int disk_write_sector(unsigned int lba, const unsigned short* buffer)
{
    if (!buffer || lba >= disk_sectors ||
        lba >= ATA_LBA28_LIMIT)
        return 0;

    ata_select(lba);

    outb(ATA_SECCOUNT, 1);
    outb(ATA_LBA_LOW, lba & 0xFF);
    outb(ATA_LBA_MID, (lba >> 8) & 0xFF);
    outb(ATA_LBA_HIGH, (lba >> 16) & 0xFF);

    outb(ATA_COMMAND, ATA_WRITE);

    if (!ata_wait(1))
        return 0;

    for (int i = 0; i < 256; i++)
        outw(ATA_DATA, buffer[i]);

    if (!ata_wait(0))
        return 0;

    outb(ATA_COMMAND, ATA_FLUSH);

    return ata_wait(0);
}
