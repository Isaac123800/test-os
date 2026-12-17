#ifndef FAT32_H
#define FAT32_H

int fat32_format(unsigned int start_lba, unsigned int sector_count);
int fat32_mount(unsigned int start_lba);

unsigned int fat32_get_cluster_count(void);
unsigned int fat32_get_fat_start(void);
unsigned int fat32_get_data_start(void);

int fat32_read_fat_entry(unsigned int cluster, unsigned int* value);
int fat32_write_fat_entry(unsigned int cluster, unsigned int value);
int fat32_allocate_cluster(unsigned int* cluster);

int fat32_link_clusters(unsigned int first, unsigned int second);
int fat32_get_next_cluster(unsigned int cluster, unsigned int* next);
int fat32_free_chain(unsigned int first);

#endif
