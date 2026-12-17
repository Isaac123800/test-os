#ifndef FAT32_H
#define FAT32_H

int fat32_format(
    unsigned int start_lba,
    unsigned int sector_count
);

#endif
