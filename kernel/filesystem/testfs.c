#include "testfs.h"
#include "../../include/blockdev.h"

#include <stddef.h>
#include <stdint.h>

#define ROOT_CLUSTER 1U

static uint16_t sector_buffer[256];
static testfs_superblock_t superblock;
static uint32_t mounted_start_lba;
static int mounted;

static void memory_copy(void* destination, const void* source,
                        uint32_t count)
{
    uint8_t* d = (uint8_t*)destination;
    const uint8_t* s = (const uint8_t*)source;

    for (uint32_t i = 0; i < count; i++)
        d[i] = s[i];
}

static void memory_zero(void* destination, uint32_t count)
{
    uint8_t* d = (uint8_t*)destination;

    for (uint32_t i = 0; i < count; i++)
        d[i] = 0;
}

static int name_valid(const char* name)
{
    if (!name || !name[0])
        return 0;

    uint32_t length = 0;

    while (name[length])
    {
        if (length >= TESTFS_NAME_MAX - 1)
            return 0;

        length++;
    }

    return 1;
}

static int name_equal(const char* a, const char* b)
{
    uint32_t i = 0;

    while (i < TESTFS_NAME_MAX)
    {
        if (a[i] != b[i])
            return 0;

        if (a[i] == 0)
            return 1;

        i++;
    }

    return 0;
}

static void clear_buffer(void)
{
    memory_zero(sector_buffer, TESTFS_SECTOR_SIZE);
}

static int read_sector(uint32_t relative_lba)
{
    if (relative_lba >= superblock.total_sectors)
        return 0;

    return blockdev_read(mounted_start_lba + relative_lba,
                         sector_buffer);
}

static int write_sector(uint32_t relative_lba)
{
    if (relative_lba >= superblock.total_sectors)
        return 0;

    return blockdev_write(mounted_start_lba + relative_lba,
                          sector_buffer);
}

static uint32_t cluster_lba(uint32_t cluster)
{
    return superblock.data_start +
           (cluster - 1U) * TESTFS_SECTORS_PER_CLUSTER;
}

static int allocation_get(uint32_t cluster, uint32_t* value)
{
    if (!value || cluster >= superblock.total_clusters)
        return 0;

    uint32_t offset = cluster * 4U;
    uint32_t sector = superblock.allocation_start +
                      offset / TESTFS_SECTOR_SIZE;
    uint32_t position = (offset % TESTFS_SECTOR_SIZE) / 4U;

    if (!read_sector(sector))
        return 0;

    *value = ((uint32_t*)sector_buffer)[position];
    return 1;
}

static int allocation_set(uint32_t cluster, uint32_t value)
{
    if (cluster >= superblock.total_clusters)
        return 0;

    uint32_t offset = cluster * 4U;
    uint32_t sector = superblock.allocation_start +
                      offset / TESTFS_SECTOR_SIZE;
    uint32_t position = (offset % TESTFS_SECTOR_SIZE) / 4U;

    if (!read_sector(sector))
        return 0;

    ((uint32_t*)sector_buffer)[position] = value;

    return write_sector(sector);
}

static int allocate_cluster(uint32_t* result)
{
    if (!result)
        return 0;

    for (uint32_t cluster = 2;
         cluster < superblock.total_clusters;
         cluster++)
    {
        uint32_t value;

        if (!allocation_get(cluster, &value))
            return 0;

        if (value == TESTFS_ENTRY_FREE)
        {
            if (!allocation_set(cluster, TESTFS_ENTRY_END))
                return 0;

            *result = cluster;
            return 1;
        }
    }

    return 0;
}

static int free_chain(uint32_t first_cluster)
{
    uint32_t cluster = first_cluster;

    for (uint32_t count = 0;
         cluster != TESTFS_ENTRY_END && count < superblock.total_clusters;
         count++)
    {
        if (cluster < 2 || cluster >= superblock.total_clusters)
            return 0;

        uint32_t next;

        if (!allocation_get(cluster, &next))
            return 0;

        if (!allocation_set(cluster, TESTFS_ENTRY_FREE))
            return 0;

        cluster = next;
    }

    return cluster == TESTFS_ENTRY_END;
}

static uint32_t root_lba(void)
{
    return cluster_lba(ROOT_CLUSTER);
}

static int directory_read(uint32_t slot,
                          testfs_directory_entry_t* entry)
{
    if (!entry || slot >= TESTFS_MAX_FILES)
        return 0;

    uint32_t sector = root_lba() + slot / 8U;
    uint32_t offset = (slot % 8U) * sizeof(*entry);

    if (!read_sector(sector))
        return 0;

    memory_copy(entry, (uint8_t*)sector_buffer + offset,
                sizeof(*entry));

    return 1;
}

static int directory_write(uint32_t slot,
                           const testfs_directory_entry_t* entry)
{
    if (!entry || slot >= TESTFS_MAX_FILES)
        return 0;

    uint32_t sector = root_lba() + slot / 8U;
    uint32_t offset = (slot % 8U) * sizeof(*entry);

    if (!read_sector(sector))
        return 0;

    memory_copy((uint8_t*)sector_buffer + offset, entry,
                sizeof(*entry));

    return write_sector(sector);
}

static int directory_find(const char* name)
{
    testfs_directory_entry_t entry;

    for (uint32_t i = 0; i < TESTFS_MAX_FILES; i++)
    {
        if (!directory_read(i, &entry))
            return -2;

        if (entry.type == TESTFS_TYPE_FILE &&
            name_equal(entry.name, name))
            return (int)i;
    }

    return -1;
}

static int directory_free_slot(void)
{
    testfs_directory_entry_t entry;

    for (uint32_t i = 0; i < TESTFS_MAX_FILES; i++)
    {
        if (!directory_read(i, &entry))
            return -1;

        if (entry.type == TESTFS_ENTRY_FREE)
            return (int)i;
    }

    return -1;
}

int testfs_format(uint32_t start_lba, uint32_t sector_count)
{
    mounted = 0;

    if (sector_count < 1024)
        return -1;

    uint32_t clusters = (sector_count - 1U) /
                        TESTFS_SECTORS_PER_CLUSTER;
    uint32_t allocation_sectors;

    do
    {
        allocation_sectors =
            (clusters * 4U + 511U) / 512U;

        uint32_t new_clusters =
            (sector_count - 1U - allocation_sectors) /
            TESTFS_SECTORS_PER_CLUSTER;

        if (new_clusters == clusters)
            break;

        clusters = new_clusters;
    }
    while (1);

    uint32_t data_start = 1U + allocation_sectors;

    if (clusters <= ROOT_CLUSTER ||
        data_start + clusters * TESTFS_SECTORS_PER_CLUSTER >
        sector_count)
        return -2;

    for (uint32_t i = 0; i < allocation_sectors; i++)
    {
        clear_buffer();

        if (!blockdev_write(start_lba + 1U + i, sector_buffer))
            return -3;
    }

    clear_buffer();

    testfs_superblock_t* sb =
        (testfs_superblock_t*)sector_buffer;

    memory_copy(sb->magic, TESTFS_MAGIC, 8);

    sb->version = TESTFS_VERSION;
    sb->sector_size = TESTFS_SECTOR_SIZE;
    sb->sectors_per_cluster = TESTFS_SECTORS_PER_CLUSTER;
    sb->total_sectors = sector_count;
    sb->total_clusters = clusters;
    sb->allocation_start = 1;
    sb->allocation_sectors = allocation_sectors;
    sb->data_start = data_start;
    sb->root_cluster = ROOT_CLUSTER;

    if (!blockdev_write(start_lba, sector_buffer))
        return -4;

    mounted_start_lba = start_lba;
    superblock = *sb;
    mounted = 1;

    if (!allocation_set(ROOT_CLUSTER, TESTFS_ENTRY_END))
    {
        mounted = 0;
        return -5;
    }

    clear_buffer();

    for (uint32_t i = 0; i < TESTFS_SECTORS_PER_CLUSTER; i++)
    {
        if (!blockdev_write(start_lba + data_start + i,
                            sector_buffer))
        {
            mounted = 0;
            return -6;
        }
    }

    return 0;
}

int testfs_mount(uint32_t start_lba)
{
    mounted = 0;

    if (!blockdev_read(start_lba, sector_buffer))
        return -1;

    testfs_superblock_t* sb =
        (testfs_superblock_t*)sector_buffer;


    if (sb->magic[0] != 'T' ||
        sb->magic[1] != 'E' ||
        sb->magic[2] != 'S' ||
        sb->magic[3] != 'T' ||
        sb->magic[4] != 'F' ||
        sb->magic[5] != 'S' ||
        sb->magic[6] != '0' ||
        sb->magic[7] != '1')
        return -2;

    if (sb->version != TESTFS_VERSION ||
        sb->sector_size != TESTFS_SECTOR_SIZE ||
        sb->sectors_per_cluster != TESTFS_SECTORS_PER_CLUSTER)
        return -3;

    if (sb->total_sectors < 1024 ||
        sb->total_clusters <= ROOT_CLUSTER ||
        sb->allocation_start != 1 ||
        sb->allocation_sectors == 0 ||
        sb->allocation_sectors * TESTFS_SECTOR_SIZE <
            sb->total_clusters * 4U ||
        sb->data_start != 1U + sb->allocation_sectors ||
        sb->data_start +
            sb->total_clusters * TESTFS_SECTORS_PER_CLUSTER >
            sb->total_sectors ||
        sb->root_cluster != ROOT_CLUSTER)
        return -4;

    superblock = *sb;
    mounted_start_lba = start_lba;
    mounted = 1;

    uint32_t root_value;

    if (!allocation_get(ROOT_CLUSTER, &root_value) ||
        root_value != TESTFS_ENTRY_END)
    {
        mounted = 0;
        return -5;
    }

    return 0;
}

int testfs_is_mounted(void)
{
    return mounted;
}

int testfs_create_file(const char* name)
{
    if (!mounted || !name_valid(name))
        return -1;

    int existing = directory_find(name);

    if (existing >= 0)
        return -2;

    if (existing == -2)
        return -3;

    int slot = directory_free_slot();

    if (slot < 0)
        return -4;

    testfs_directory_entry_t entry;
    memory_zero(&entry, sizeof(entry));

    uint32_t i = 0;

    while (name[i])
    {
        entry.name[i] = name[i];
        i++;
    }

    entry.type = TESTFS_TYPE_FILE;

    if (!directory_write((uint32_t)slot, &entry))
        return -5;

    return 0;
}

int testfs_write_file(const char* name, const void* data,
                      uint32_t size)
{
    if (!mounted || !name_valid(name) || (!data && size))
        return -1;

    int slot = directory_find(name);

    if (slot == -2)
        return -2;

    if (slot == -1)
    {
        if (testfs_create_file(name) != 0)
            return -3;

        slot = directory_find(name);

        if (slot < 0)
            return -4;
    }

    testfs_directory_entry_t entry;

    if (!directory_read((uint32_t)slot, &entry))
        return -5;

    uint32_t old_first = entry.first_cluster;
    uint32_t new_first = 0;
    uint32_t previous = 0;
    uint32_t offset = 0;

    uint32_t clusters_needed =
        (size + TESTFS_CLUSTER_SIZE - 1U) /
        TESTFS_CLUSTER_SIZE;

    for (uint32_t i = 0; i < clusters_needed; i++)
    {
        uint32_t cluster;

        if (!allocate_cluster(&cluster))
        {
            if (new_first)
                free_chain(new_first);

            return -6;
        }

        if (!new_first)
            new_first = cluster;

        if (previous &&
            !allocation_set(previous, cluster))
        {
            free_chain(new_first);
            return -7;
        }

        previous = cluster;

        uint32_t remaining = size - offset;
        uint32_t bytes = remaining;

        if (bytes > TESTFS_CLUSTER_SIZE)
            bytes = TESTFS_CLUSTER_SIZE;

        for (uint32_t sector = 0;
             sector < TESTFS_SECTORS_PER_CLUSTER;
             sector++)
        {
            clear_buffer();

            uint32_t sector_bytes = bytes;

            if (sector_bytes > TESTFS_SECTOR_SIZE)
                sector_bytes = TESTFS_SECTOR_SIZE;

            if (sector_bytes)
            {
                memory_copy(sector_buffer,
                            (const uint8_t*)data + offset,
                            sector_bytes);

                offset += sector_bytes;
                bytes -= sector_bytes;
            }

            if (!blockdev_write(
                    mounted_start_lba +
                    cluster_lba(cluster) + sector,
                    sector_buffer))
            {
                free_chain(new_first);
                return -8;
            }
        }
    }

    entry.size = size;
    entry.first_cluster = new_first;

    if (!directory_write((uint32_t)slot, &entry))
    {
        if (new_first)
            free_chain(new_first);

        return -9;
    }

    if (old_first && !free_chain(old_first))
        return -10;

    return 0;
}

int testfs_read_file(const char* name, void* buffer,
                     uint32_t capacity)
{
    if (!mounted || !name_valid(name) || !buffer)
        return -1;

    int slot = directory_find(name);

    if (slot < 0)
        return -2;

    testfs_directory_entry_t entry;

    if (!directory_read((uint32_t)slot, &entry))
        return -3;

    if (entry.size > capacity)
        return -4;

    if (entry.size == 0)
        return 0;

    uint32_t cluster = entry.first_cluster;
    uint32_t remaining = entry.size;
    uint32_t output_offset = 0;

    while (remaining)
    {
        if (cluster < 2 || cluster >= superblock.total_clusters)
            return -5;

        for (uint32_t sector = 0;
             sector < TESTFS_SECTORS_PER_CLUSTER && remaining;
             sector++)
        {
            if (!blockdev_read(
                    mounted_start_lba +
                    cluster_lba(cluster) + sector,
                    sector_buffer))
                return -6;

            uint32_t bytes = remaining;

            if (bytes > TESTFS_SECTOR_SIZE)
                bytes = TESTFS_SECTOR_SIZE;

            memory_copy((uint8_t*)buffer + output_offset,
                        sector_buffer, bytes);

            output_offset += bytes;
            remaining -= bytes;
        }

        if (remaining)
        {
            uint32_t next;

            if (!allocation_get(cluster, &next) ||
                next == TESTFS_ENTRY_END)
                return -7;

            cluster = next;
        }
    }

    return (int)entry.size;
}

int testfs_delete_file(const char* name)
{
    if (!mounted || !name_valid(name))
        return -1;

    int slot = directory_find(name);

    if (slot < 0)
        return -2;

    testfs_directory_entry_t entry;

    if (!directory_read((uint32_t)slot, &entry))
        return -3;

    if (entry.first_cluster &&
        !free_chain(entry.first_cluster))
        return -4;

    memory_zero(&entry, sizeof(entry));

    if (!directory_write((uint32_t)slot, &entry))
        return -5;

    return 0;
}

int testfs_list_files(void)
{
    if (!mounted)
        return -1;

    int count = 0;
    testfs_directory_entry_t entry;

    for (uint32_t i = 0; i < TESTFS_MAX_FILES; i++)
    {
        if (!directory_read(i, &entry))
            return -2;

        if (entry.type == TESTFS_TYPE_FILE)
            count++;
    }

    return count;
}


int testfs_get_file_info(uint32_t index, char* name,
                         uint32_t name_capacity, uint32_t* size)
{
    if (!mounted || index >= TESTFS_MAX_FILES ||
        !name || name_capacity == 0 || !size)
        return 0;

    testfs_directory_entry_t entry;

    if (!directory_read(index, &entry))
        return 0;

    if (entry.type != TESTFS_TYPE_FILE)
        return 0;

    uint32_t i = 0;

    while (i + 1 < name_capacity && i < TESTFS_NAME_MAX &&
           entry.name[i])
    {
        name[i] = entry.name[i];
        i++;
    }

    name[i] = '\0';
    *size = entry.size;

    return 1;
}
