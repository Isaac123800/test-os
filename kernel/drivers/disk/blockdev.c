#include "blockdev.h"
#include "../../disk.h"

static uint32_t total_sectors = 0;

int blockdev_init(void)
{
    char model[41];
    return disk_identify(model, &total_sectors);
}

uint32_t blockdev_sector_count(void)
{
    return total_sectors;
}

int blockdev_read(uint32_t lba, uint16_t* buffer)
{
    if (!total_sectors || lba >= total_sectors)
        return 0;

    return disk_read_sector(lba, buffer);
}

int blockdev_write(uint32_t lba, const uint16_t* buffer)
{
    if (!total_sectors || lba >= total_sectors)
        return 0;

    return disk_write_sector(lba, buffer);
}
