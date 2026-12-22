#ifndef TESTFS_H
#define TESTFS_H

#include <stdint.h>

#define TESTFS_MAGIC "TESTFS01"
#define TESTFS_VERSION 1

#define TESTFS_SECTOR_SIZE 512U
#define TESTFS_SECTORS_PER_CLUSTER 4U
#define TESTFS_CLUSTER_SIZE 2048U

#define TESTFS_ENTRY_FREE 0U
#define TESTFS_ENTRY_END  0xFFFFFFFFU

#define TESTFS_NAME_MAX 48U
#define TESTFS_MAX_FILES 32U

#define TESTFS_TYPE_FILE 1U
#define TESTFS_TYPE_DIRECTORY 2U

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

typedef struct
{
    char name[TESTFS_NAME_MAX];
    uint32_t size;
    uint32_t first_cluster;
    uint8_t type;
    uint8_t reserved[7];
} __attribute__((packed)) testfs_directory_entry_t;

int testfs_format(uint32_t start_lba, uint32_t sector_count);
int testfs_mount(uint32_t start_lba);
int testfs_is_mounted(void);

int testfs_create_file(const char* name);
int testfs_write_file(const char* name, const void* data, uint32_t size);
int testfs_read_file(const char* name, void* buffer, uint32_t capacity);
int testfs_delete_file(const char* name);
int testfs_list_files(void);
int testfs_get_file_info(uint32_t index, char* name, uint32_t name_capacity, uint32_t* size);

#endif
