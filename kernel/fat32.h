#ifndef FAT32_H
#define FAT32_H

int fat32_format(
    unsigned int start_lba,
    unsigned int sector_count
);

int fat32_mount(unsigned int start_lba);

unsigned int fat32_get_cluster_count(void);
unsigned int fat32_get_fat_start(void);
unsigned int fat32_get_data_start(void);

#endif
