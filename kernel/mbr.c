
#include "mbr.h"
#include "disk.h"

#define MBR_SIGNATURE 0xAA55
#define MBR_PARTITION_OFFSET 446
#define MBR_PARTITION_SIZE 16
#define MBR_PARTITION_COUNT 4
#define MBR_MIN_START 2048
#define MBR_TYPE_FAT32_LBA 0x0C

static unsigned short sector[256];

static unsigned int read_u32(const unsigned char* p)
{
    return (unsigned int)p[0]
         | ((unsigned int)p[1] << 8)
         | ((unsigned int)p[2] << 16)
         | ((unsigned int)p[3] << 24);
}

static void write_u32(unsigned char* p, unsigned int value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

static unsigned char* entry(unsigned int number)
{
    unsigned char* bytes = (unsigned char*)sector;
    return bytes + MBR_PARTITION_OFFSET
                 + (number * MBR_PARTITION_SIZE);
}

static int entries_are_empty(void)
{
    unsigned int i;
    unsigned int j;

    for (i = 0; i < MBR_PARTITION_COUNT; i++)
    {
        unsigned char* p = entry(i);

        for (j = 0; j < MBR_PARTITION_SIZE; j++)
        {
            if (p[j] != 0)
                return 0;
        }
    }

    return 1;
}

int mbr_read(void)
{
    if (!disk_read_sector(0, sector))
        return 0;

    return sector[255] == MBR_SIGNATURE;
}

int mbr_create_partition(
    unsigned int number,
    unsigned int start_lba,
    unsigned int sector_count
)
{
    unsigned int disk_sectors;
    unsigned int i;
    unsigned int end_lba;
    unsigned char* new_entry;

    if (number < 1 || number > 4)
        return 0;

    if (start_lba < MBR_MIN_START || sector_count == 0)
        return 0;

    if (!disk_identify((char[41]){0}, &disk_sectors))
        return 0;

    if (start_lba >= disk_sectors)
        return 0;

    if (sector_count > disk_sectors - start_lba)
        return 0;

    end_lba = start_lba + sector_count;

    if (!disk_read_sector(0, sector))
        return 0;

    if (sector[255] != MBR_SIGNATURE)
    {
        if (!entries_are_empty())
            return 0;
    }

    new_entry = entry(number - 1);

    if (new_entry[4] != 0)
        return 0;

    for (i = 0; i < MBR_PARTITION_COUNT; i++)
    {
        unsigned char* existing = entry(i);
        unsigned int existing_start;
        unsigned int existing_size;
        unsigned int existing_end;

        if (existing[4] == 0)
            continue;

        existing_start = read_u32(existing + 8);
        existing_size = read_u32(existing + 12);

        if (existing_size == 0)
            return 0;

        existing_end = existing_start + existing_size;

        if (existing_end < existing_start)
            return 0;

        if (start_lba < existing_end &&
            existing_start < end_lba)
            return 0;
    }

    new_entry[0] = 0x00;
    new_entry[1] = 0xFF;
    new_entry[2] = 0xFF;
    new_entry[3] = 0xFF;
    new_entry[4] = MBR_TYPE_FAT32_LBA;
    new_entry[5] = 0xFF;
    new_entry[6] = 0xFF;
    new_entry[7] = 0xFF;

    write_u32(new_entry + 8, start_lba);
    write_u32(new_entry + 12, sector_count);

    sector[255] = MBR_SIGNATURE;

    return disk_write_sector(0, sector);
}
