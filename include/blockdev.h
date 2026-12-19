#ifndef BLOCKDEV_H
#define BLOCKDEV_H

#include <stdint.h>

int blockdev_init(void);
uint32_t blockdev_sector_count(void);
int blockdev_read(uint32_t lba, uint16_t* buffer);
int blockdev_write(uint32_t lba, const uint16_t* buffer);

#endif
