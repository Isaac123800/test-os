#include "fat32_loader.h"

#define FAT32_SIGNATURE 0xAA55
#define FAT32_MAX_SECTORS_PER_CLUSTER 8

static unsigned short read16(const unsigned char* p)
{
    return (unsigned short)(
        p[0] | ((unsigned short)p[1] << 8)
    );
}

static unsigned int read32(const unsigned char* p)
{
    return (unsigned int)p[0]
         | ((unsigned int)p[1] << 8)
         | ((unsigned int)p[2] << 16)
         | ((unsigned int)p[3] << 24);
}

int fat32_loader_mount(
    unsigned int partition_start,
    fat32_volume_t* volume
)
{
    unsigned char* b;
    unsigned int fat_area;
    unsigned int data_sectors;
    unsigned int cluster_count;

    if (!volume)
        return 0;

    /*
       The boot sector will be supplied by the
       BIOS disk-reading layer.
       This function is geometry-only for now.
    */

    (void)partition_start;
    (void)b;
    (void)fat_area;
    (void)data_sectors;
    (void)cluster_count;

    return 0;
}
