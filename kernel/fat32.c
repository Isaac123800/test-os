#include "fat32.h"
#include "disk.h"

#define SECTOR_SIZE 512U
#define RESERVED_SECTORS 32U
#define FAT_COUNT 2U
#define ROOT_CLUSTER 2U
#define MIN_FAT32_CLUSTERS 65525U
#define LBA28_LIMIT 0x10000000U
#define FAT_MASK 0x0FFFFFFFU
#define FAT_EOC 0x0FFFFFFFU

static unsigned short sector[256];

static unsigned int mounted_start;
static unsigned int mounted_fat_size;
static unsigned int mounted_clusters;
static unsigned int mounted_fat_start;
static unsigned int mounted_data_start;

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

static unsigned int get16(const unsigned char* p)
{
    return (unsigned int)p[0] |
           ((unsigned int)p[1] << 8);
}

static unsigned int get32(const unsigned char* p)
{
    return (unsigned int)p[0] |
           ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) |
           ((unsigned int)p[3] << 24);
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

/* ---------------------------------------------------------
   FAT32 FORMATTER
   --------------------------------------------------------- */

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
        start_lba >= disk_get_sector_count() ||
        sector_count > disk_get_sector_count() - start_lba)
        return 0;

    if (sector_count < 70000U)
        return 0;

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

    if (!write_sector(start_lba, sector_count, 6))
        return 0;

    /* FSInfo */

    clear_sector();
    b = (unsigned char*)sector;

    put32(b, 0x41615252);
    put32(b + 484, 0x61417272);
    put32(b + 488, clusters - 1);
    put32(b + 492, 3);
    put32(b + 508, 0xAA550000);

    if (!write_sector(start_lba, sector_count, 1))
        return 0;

    if (!write_sector(start_lba, sector_count, 7))
        return 0;

    /* Initialise both FAT copies */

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

    /* Clear root directory cluster */

    clear_sector();

    unsigned int root_offset =
        RESERVED_SECTORS + FAT_COUNT * fat_size;

    if (!write_sector(start_lba, sector_count, root_offset))
        return 0;

    return 1;
}

/* ---------------------------------------------------------
   FAT32 MOUNTING
   --------------------------------------------------------- */

int fat32_mount(unsigned int start_lba)
{
    unsigned char* b;
    unsigned int bytes_per_sector;
    unsigned int sectors_per_cluster;
    unsigned int reserved;
    unsigned int fats;
    unsigned int fat_size;
    unsigned int total_sectors;
    unsigned int data_sectors;
    unsigned int clusters;
    unsigned int root;

    mounted_start = 0;
    mounted_clusters = 0;

    if (start_lba >= disk_get_sector_count())
        return 0;

    if (!disk_read_sector(start_lba, sector))
        return 0;

    b = (unsigned char*)sector;

    if (b[510] != 0x55 || b[511] != 0xAA)
        return 0;

    bytes_per_sector = get16(b + 11);
    sectors_per_cluster = b[13];
    reserved = get16(b + 14);
    fats = b[16];
    total_sectors = get32(b + 32);
    fat_size = get32(b + 36);
    root = get32(b + 44);

    if (bytes_per_sector != SECTOR_SIZE ||
        sectors_per_cluster != 1 ||
        reserved == 0 ||
        fats != FAT_COUNT ||
        fat_size == 0 ||
        total_sectors == 0 ||
        root < 2)
        return 0;

    if (total_sectors > disk_get_sector_count() - start_lba)
        return 0;

    if (reserved + fats * fat_size >= total_sectors)
        return 0;

    data_sectors =
        total_sectors - reserved - fats * fat_size;

    clusters = data_sectors / sectors_per_cluster;

    if (clusters < MIN_FAT32_CLUSTERS ||
        root >= clusters + 2)
        return 0;

    mounted_start = start_lba;
    mounted_fat_size = fat_size;
    mounted_clusters = clusters;
    mounted_fat_start = start_lba + reserved;
    mounted_data_start =
        start_lba + reserved + fats * fat_size;

    return 1;
}

/* ---------------------------------------------------------
   FILESYSTEM INFORMATION
   --------------------------------------------------------- */

unsigned int fat32_get_cluster_count(void)
{
    return mounted_clusters;
}

unsigned int fat32_get_fat_start(void)
{
    return mounted_fat_start;
}

unsigned int fat32_get_data_start(void)
{
    return mounted_data_start;
}

/* ---------------------------------------------------------
   FAT ENTRY READING
   --------------------------------------------------------- */

int fat32_read_fat_entry(
    unsigned int cluster,
    unsigned int* value
)
{
    unsigned int byte_offset;
    unsigned int sector_offset;
    unsigned int entry_offset;
    unsigned char* p;

    if (!mounted_start ||
        !value ||
        cluster >= mounted_clusters + 2)
        return 0;

    byte_offset = cluster * 4U;
    sector_offset = byte_offset / SECTOR_SIZE;
    entry_offset = byte_offset % SECTOR_SIZE;

    if (sector_offset >= mounted_fat_size)
        return 0;

    if (!disk_read_sector(
        mounted_fat_start + sector_offset,
        sector))
        return 0;

    p = (unsigned char*)sector + entry_offset;

    *value = get32(p) & FAT_MASK;

    return 1;
}

/* ---------------------------------------------------------
   FAT ENTRY WRITING
   --------------------------------------------------------- */

int fat32_write_fat_entry(
    unsigned int cluster,
    unsigned int value
)
{
    unsigned int byte_offset;
    unsigned int sector_offset;
    unsigned int entry_offset;

    if (!mounted_start ||
        cluster >= mounted_clusters + 2)
        return 0;

    byte_offset = cluster * 4U;
    sector_offset = byte_offset / SECTOR_SIZE;
    entry_offset = byte_offset % SECTOR_SIZE;

    if (sector_offset >= mounted_fat_size)
        return 0;

    for (unsigned int fat = 0; fat < FAT_COUNT; fat++)
    {
        unsigned int lba =
            mounted_fat_start +
            fat * mounted_fat_size +
            sector_offset;

        if (!disk_read_sector(lba, sector))
            return 0;

        unsigned char* p =
            (unsigned char*)sector + entry_offset;

        unsigned int old_value = get32(p);

        put32(
            p,
            (old_value & 0xF0000000U) |
            (value & FAT_MASK)
        );

        if (!disk_write_sector(lba, sector))
            return 0;
    }

    return 1;
}

/* ---------------------------------------------------------
   CLUSTER ALLOCATION
   --------------------------------------------------------- */

int fat32_allocate_cluster(unsigned int* cluster)
{
    unsigned int value;

    if (!mounted_start || !cluster)
        return 0;

    for (unsigned int i = 2;
         i < mounted_clusters + 2;
         i++)
    {
        if (!fat32_read_fat_entry(i, &value))
            return 0;

        if (value == 0)
        {
            if (!fat32_write_fat_entry(i, FAT_EOC))
                return 0;

            *cluster = i;
            return 1;
        }
    }

    return 0;
}

/* ---------------------------------------------------------
   CLUSTER CHAIN LINKING
   --------------------------------------------------------- */

int fat32_link_clusters(
    unsigned int first,
    unsigned int second
)
{
    if (!mounted_start ||
        first < 2 ||
        second < 2 ||
        first >= mounted_clusters + 2 ||
        second >= mounted_clusters + 2 ||
        first == second)
        return 0;

    return fat32_write_fat_entry(first, second);
}

/* ---------------------------------------------------------
   GET NEXT CLUSTER
   --------------------------------------------------------- */

int fat32_get_next_cluster(
    unsigned int cluster,
    unsigned int* next
)
{
    unsigned int value;

    if (!mounted_start ||
        !next ||
        cluster < 2 ||
        cluster >= mounted_clusters + 2)
        return 0;

    if (!fat32_read_fat_entry(cluster, &value))
        return 0;

    if (value >= 0x0FFFFFF8U)
        return 0;

    if (value < 2 ||
        value >= mounted_clusters + 2)
        return 0;

    *next = value;

    return 1;
}

/* ---------------------------------------------------------
   FREE CLUSTER CHAIN
   --------------------------------------------------------- */

int fat32_free_chain(unsigned int first)
{
    unsigned int current = first;

    if (!mounted_start ||
        first < 2 ||
        first >= mounted_clusters + 2)
        return 0;

    for (unsigned int count = 0;
         count < mounted_clusters;
         count++)
    {
        unsigned int value;

        if (!fat32_read_fat_entry(current, &value))
            return 0;

        if (value >= 0x0FFFFFF8U)
            return fat32_write_fat_entry(current, 0);

        if (value < 2 ||
            value >= mounted_clusters + 2)
            return 0;

        unsigned int next = value;

        if (!fat32_write_fat_entry(current, 0))
            return 0;

        current = next;
    }

    return 0;
}
