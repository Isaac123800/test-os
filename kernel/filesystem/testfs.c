#include "testfs.h"

#include <stddef.h>
#include <stdint.h>

/*
 * Disk functions will be supplied by the kernel's disk driver.
 */
extern int disk_read_sector(
    unsigned int lba,
    unsigned short* buffer
);

extern int disk_write_sector(
    unsigned int lba,
    const unsigned short* buffer
);

static unsigned short sector_buffer[256];

static testfs_superblock_t superblock;

static int write_sector(uint32_t lba)
{
    return disk_write_sector(
        lba,
        sector_buffer
    );
}

static int read_sector(uint32_t lba)
{
    return disk_read_sector(
        lba,
        sector_buffer
    );
}

int testfs_format(uint32_t start_lba, uint32_t sector_count)
{
    uint32_t allocation_sectors;
    uint32_t total_clusters;
    uint32_t data_start;

    if (sector_count < 1024)
        return -1;

    total_clusters =
        (sector_count - 1) /
        TESTFS_SECTORS_PER_CLUSTER;

    allocation_sectors =
        ((total_clusters * 4) +
         TESTFS_SECTOR_SIZE - 1) /
        TESTFS_SECTOR_SIZE;

    data_start = 1 + allocation_sectors;

    if (data_start >= sector_count)
        return -1;

    for (uint32_t i = 0; i < 256; i++)
        sector_buffer[i] = 0;

    for (uint32_t i = 0; i < allocation_sectors; i++)
    {
        if (write_sector(start_lba + 1 + i))
            return -2;
    }

    for (uint32_t i = 0; i < 256; i++)
        sector_buffer[i] = 0;

    superblock.magic[0] = 'T';
    superblock.magic[1] = 'E';
    superblock.magic[2] = 'S';
    superblock.magic[3] = 'T';
    superblock.magic[4] = 'F';
    superblock.magic[5] = 'S';
    superblock.magic[6] = '0';
    superblock.magic[7] = '1';

    superblock.version = TESTFS_VERSION;
    superblock.sector_size = TESTFS_SECTOR_SIZE;
    superblock.sectors_per_cluster =
        TESTFS_SECTORS_PER_CLUSTER;

    superblock.total_sectors = sector_count;
    superblock.total_clusters = total_clusters;

    superblock.allocation_start = 1;
    superblock.allocation_sectors =
        allocation_sectors;

    superblock.data_start = data_start;
    superblock.root_cluster = 0;

    for (uint32_t i = 0; i < 256; i++)
        sector_buffer[i] = 0;

    uint8_t* bytes = (uint8_t*)&superblock;

    for (uint32_t i = 0; i < sizeof(superblock); i++)
        ((uint8_t*)sector_buffer)[i] = bytes[i];

    if (write_sector(start_lba))
        return -3;

    return 0;
}

int testfs_mount(uint32_t start_lba)
{
    if (read_sector(start_lba))
        return -1;

    uint8_t* bytes = (uint8_t*)sector_buffer;

    for (uint32_t i = 0; i < 8; i++)
    {
        if (bytes[i] != TESTFS_MAGIC[i])
            return -2;
    }

    uint8_t* destination = (uint8_t*)&superblock;

    for (uint32_t i = 0; i < sizeof(superblock); i++)
        destination[i] = bytes[i];

    if (superblock.version != TESTFS_VERSION)
        return -3;

    if (superblock.sector_size != TESTFS_SECTOR_SIZE)
        return -4;

    return 0;
}
