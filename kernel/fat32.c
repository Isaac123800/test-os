#include "fat32.h"
#include "disk.h"

#define SECTOR_SIZE 512U
#define RESERVED_SECTORS 32U
#define FAT_COUNT 2U
#define ROOT_CLUSTER 2U
#define MIN_FAT32_CLUSTERS 65525U
#define LBA28_LIMIT 0x10000000U

static unsigned short sector[256];

static void put16(unsigned char* p, unsigned int value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

static void put32(unsigned char* p, unsigned int value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

static void clear_sector(void)
{
    for (unsigned int i = 0; i < 256; i++)
        sector[i] = 0;
}

static int write_sector(
    unsigned int start,
    unsigned int count,
    unsigned int offset
)
{
    if (offset >= count)
        return 0;

    if (start >= LBA28_LIMIT ||
        offset >= LBA28_LIMIT - start)
        return 0;

    if (start + offset >= disk_get_sector_count())
        return 0;

    return disk_write_sector(start + offset, sector);
}

int fat32_format(
    unsigned int start_lba,
    unsigned int sector_count
)
{
    unsigned int fat_size = 1;
    unsigned int data_sectors;
    unsigned int clusters;
    unsigned int previous_size;

    if (sector_count == 0 ||
        start_lba >= LBA28_LIMIT ||
        sector_count > LBA28_LIMIT - start_lba ||
        sector_count > disk_get_sector_count() - start_lba)
        return 0;

    if (sector_count < 70000U)
        return 0;

    /*
       Calculate FAT size until the layout stabilises.
       This implementation uses one sector per cluster.
    */
    do
    {
        previous_size = fat_size;

        if (RESERVED_SECTORS + FAT_COUNT * fat_size >= sector_count)
            return 0;

        data_sectors =
            sector_count - RESERVED_SECTORS -
            FAT_COUNT * fat_size;

        clusters = data_sectors;

        fat_size = ((clusters + 2U) * 4U + 511U) / 512U;

    } while (fat_size != previous_size);

    data_sectors =
        sector_count - RESERVED_SECTORS -
        FAT_COUNT * fat_size;

    clusters = data_sectors;

    if (clusters < MIN_FAT32_CLUSTERS)
        return 0;

    /*
       Build primary FAT32 boot sector.
    */
    clear_sector();

    unsigned char* b = (unsigned char*)sector;

    b[0] = 0xEB;
    b[1] = 0x58;
    b[2] = 0x90;

    b[3] = 't';
    b[4] = 'e';
    b[5] = 's';
    b[6] = 't';
    b[7] = 'O';
    b[8] = 'S';
    b[9] = ' ';

    put16(b + 11, SECTOR_SIZE);
    b[13] = 1;
    put16(b + 14, RESERVED_SECTORS);
    b[16] = FAT_COUNT;
    put16(b + 17, 0);
    put16(b + 19, 0);
    b[21] = 0xF8;
    put16(b + 22, 0);
    put16(b + 24, 63);
    put16(b + 26, 255);

    put32(b + 28, start_lba);
    put32(b + 32, sector_count);
    put32(b + 36, fat_size);

    put16(b + 40, 0);
    put16(b + 42, 0);
    put32(b + 44, ROOT_CLUSTER);
    put16(b + 48, 1);
    put16(b + 50, 6);

    b[64] = 0x80;
    b[66] = 0x29;

    put32(b + 67, 0x12345678);

    b[71] = 'T';
    b[72] = 'E';
    b[73] = 'S';
    b[74] = 'T';
    b[75] = 'O';
    b[76] = 'S';

    b[82] = 'F';
    b[83] = 'A';
    b[84] = 'T';
    b[85] = '3';
    b[86] = '2';

    b[510] = 0x55;
    b[511] = 0xAA;

    if (!write_sector(start_lba, sector_count, 0))
        return 0;

    /*
       Backup boot sector.
    */
    if (!write_sector(start_lba, sector_count, 6))
        return 0;

    /*
       Primary FSInfo.
    */
    clear_sector();
    b = (unsigned char*)sector;

    put32(b, 0x41615252);
    put32(b + 484, 0x61417272);
    put32(b + 488, clusters - 1);
    put32(b + 492, 3);
    put32(b + 508, 0xAA550000);

    if (!write_sector(start_lba, sector_count, 1))
        return 0;

    /*
       Backup FSInfo.
    */
    if (!write_sector(start_lba, sector_count, 7))
        return 0;

    /*
       Initialise both FATs.
       Entry 0: media descriptor.
       Entry 1: reserved.
       Entry 2: root directory, end of chain.
    */
    for (unsigned int fat = 0; fat < FAT_COUNT; fat++)
    {
        for (unsigned int i = 0; i < fat_size; i++)
        {
            clear_sector();

            if (i == 0)
            {
                unsigned char* f = (unsigned char*)sector;

                put32(f, 0x0FFFFFF8);
                put32(f + 4, 0x0FFFFFFF);
                put32(f + 8, 0x0FFFFFFF);
            }

            unsigned int offset =
                RESERVED_SECTORS + fat * fat_size + i;

            if (!write_sector(start_lba, sector_count, offset))
                return 0;
        }
    }

    /*
       Clear root directory cluster.
    */
    clear_sector();

    unsigned int root_offset =
        RESERVED_SECTORS + FAT_COUNT * fat_size;

    if (!write_sector(start_lba, sector_count, root_offset))
        return 0;

    return 1;
}
