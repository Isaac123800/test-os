#ifndef FAT32_LOADER_H
#define FAT32_LOADER_H

#define FAT32_SECTOR_SIZE 512

#define FAT32_MAX_FATS 2
#define FAT32_MAX_CLUSTER_SIZE 8

#define FAT32_ROOT_CLUSTER 2

typedef struct
{
    unsigned int partition_start;

    unsigned int total_sectors;
    unsigned int fat_size;
    unsigned int data_start;

    unsigned int root_cluster;

    unsigned short reserved_sectors;

    unsigned char sectors_per_cluster;
    unsigned char fat_count;

} fat32_volume_t;

int fat32_loader_mount(
    unsigned int partition_start,
    fat32_volume_t* volume
);

int fat32_loader_find_file(
    fat32_volume_t* volume,
    const char* filename,
    unsigned int* first_cluster,
    unsigned int* file_size
);

int fat32_loader_read_file(
    fat32_volume_t* volume,
    unsigned int first_cluster,
    unsigned int file_size,
    unsigned int destination
);

#endif
