#include "fat32.h"
#include "disk.h"

#define SECTOR_SIZE       512
#define FAT32_RESERVED    32
#define FAT32_FATS        2
#define FAT32_ROOT_CLUSTER 2
#define FAT32_MIN_CLUSTERS 65525U
#define FAT32_MAX_LBA     0x10000000U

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

static int write_relative(
    unsigned int start,
    unsigned int count,
    unsigned int offset
)
{
    if (offset >= count)
        return 0;

    if (start >= FAT32_MAX_LBA ||
        offset >= FAT32_MAX_LBA - start)
        return 0;

    return disk_write_sector(start + offset, sector);
}

static void clear_sector(void)
{
    for (unsigned int i = 0; i < 256; i++)
        sector[i] = 0;
}

int fat32_format(
    unsigned int start_lba,
    unsigned int sector_count
)
{
    unsigned int sectors_per_cluster = 1;
    unsigned int reserved = FAT32_RESERVED;
    unsigned int fat_count = FAT32_FATS;
    unsigned int fat_size = 1;
    unsigned int data_sectors;
    unsigned int cluster_count;
    unsigned int previous_fat_size;

    if (sector_count < 70000U)
        return 0;

    if (start_lba >= FAT32_MAX_LBA ||
        sector_count > FAT32_MAX_LBA - start_lba)
        return 0;

    if (start_lba + sector_count > disk_get_sector_count())
        return 0;

    /*
       Find a FAT size that can describe every data cluster.
       FAT32 entries occupy four bytes each.
    */
    do
    {
        previous_fat_size = fat_size;

        if (reserved + fat_count * fat_size >= sector_count)
            return 0;

        data_sectors =
            sector_count - reserved - fat_count * fat_size;

        cluster_count = data_sectors / sectors_per_cluster;

        fat_size =
            ((cluster_count + 2U) * 4U + 511U) / 512U;

    } while (fat_size != previous_fat_size);

    data_sectors =
        sector_count - reserved - fat_count * fat_size;

    cluster_count = data_sectors / sectors_per_cluster;

    if (cluster_count < FAT32_MIN_CLUSTERS)
        return 0;

    /*
       Build the FAT32 boot sector.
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

    put16(b + 11, 512);
    b[13] = (unsigned char)sectors_per_cluster;
    put16(b + 14, reserved);
    b[16] = (unsigned char)fat_count;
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
    put32(b + 44, FAT32_ROOT_CLUSTER);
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
    b[77] = ' ';
    b[78] = ' ';
    b[79] = ' ';

    b[82] = 'F';
    b[83] = 'A';
    b[84] = 'T';
    b[85] = '3';
    b[86] = '2';
    b[87] = ' ';
    b[88] = ' ';
    b[89] = ' ';

    b[510] = 0x55;
    b[511] = 0xAA;

    if (!write_relative(start_lba, sector_count, 0))
        return 0;

    /*
       Write the backup boot sector.
    */
    if (!write_relative(start_lba, sector_count, 6))
        return 0;

    /*
       Initialise the FSInfo sector.
    */
    clear_sector();
    b = (unsigned char*)sector;

    put32(b, 0x41615252);
    put32(b + 484, 0x61417272);
    put32(b + 488, cluster_count - 1);
    put32(b + 492, 3);
    put32(b + 508, 0xAA550000);

    if (!write_relative(start_lba, sector_count, 1))
        return 0;

    /*
       Backup FSInfo sector.
    */
    if (!write_relative(start_lba, sector_count, 7))
        return 0;

    /*
       Initialise both FAT copies.
       FAT entries 0 and 1 are reserved.
       Cluster 2 is the root directory.
    */
    for (unsigned int fat = 0; fat < fat_count; fat++)
    {
        for (unsigned int i = 0; i < fat_size; i++)
        {
            clear_sector();

            if (i == 0)
            {
                sector[0] = 0xFFF8;
                sector[1] = 0xFFFF;
                sector[2] = 0xFFFF;
                sector[3] = 0x0FFF;
            }

            unsigned int offset =
                reserved + fat * fat_size + i;

            if (!write_relative(start_lba, sector_count, offset))
                return 0;
        }
    }

    /*
       Initialise the root directory cluster.
    */
    clear_sector();

    unsigned int root_offset =
        reserved + fat_count * fat_size;

    if (!write_relative(
            start_lba,
            sector_count,
            root_offset))
        return 0;

    return 1;
}
