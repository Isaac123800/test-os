#ifndef MBR_H
#define MBR_H

int mbr_read(unsigned short* buffer);
int mbr_initialize(void);

int mbr_create_partition(
    unsigned int number,
    unsigned int start_lba,
    unsigned int sector_count
);

#endif
