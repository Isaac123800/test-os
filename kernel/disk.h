#ifndef DISK_H
#define DISK_H

int disk_identify(char* model, unsigned int* sectors);

int disk_read_sector(
    unsigned int lba,
    unsigned short* buffer
);

int disk_write_sector(
    unsigned int lba,
    const unsigned short* buffer
);

#endif
