#ifndef TESTFS_H
#define TESTFS_H

#include <stdint.h>

#define TESTFS_MAGIC "TESTFS01"
#define TESTFS_VERSION 1

#define TESTFS_SECTOR_SIZE 512
#define TESTFS_SECTORS_PER_CLUSTER 4

#define TESTFS_ENTRY_FREE 0
#define TESTFS_ENTRY_END  0xFFFFFFFF

typedef struct
{
    char magic[8];

    uint32_t version;
    uint32_t sector_size;
    uint32_t sectors_per_cluster;

    uint32_t total_sectors;
    uint32_t total_clusters;

    uint32_t allocation_start;
    uint32_t allocation_sectors;

    uint32_t data_start;
    uint32_t root_cluster;

    uint8_t reserved[468];

} __attribute__((packed)) testfs_superblock_t;

int testfs_format(uint32_t start_lba, uint32_t sector_count);
int testfs_mount(uint32_t start_lba);

#endif
