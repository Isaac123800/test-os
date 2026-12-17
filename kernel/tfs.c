
#include "tfs.h"
#include "disk.h"

#define TFS_MAGIC "TFS1"
#define TFS_VERSION 1

#define TFS_HEADER_SECTOR 1
#define TFS_DIRECTORY_SECTOR 2
#define TFS_DATA_START 3

#define TFS_MAX_FILES 32
#define TFS_SECTORS_PER_FILE 8
#define TFS_FILE_SIZE (TFS_SECTORS_PER_FILE * 512)

typedef struct __attribute__((packed))
{
    char magic[4];
    unsigned int version;
    unsigned int max_files;
    unsigned int sectors_per_file;
    unsigned int data_start;
    unsigned int total_sectors;
} TFSHeader;

typedef struct __attribute__((packed))
{
    char name[12];
    unsigned int size;
} TFSDirectoryEntry;

static TFSDirectoryEntry directory[TFS_MAX_FILES];
static int mounted = 0;

static unsigned int string_length(const char* str)
{
    unsigned int length = 0;

    while (str[length] != '\0')
        length++;

    return length;
}

static int string_equal(const char* a, const char* b)
{
    unsigned int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
            return 0;

        i++;
    }

    return a[i] == b[i];
}

static int valid_name(const char* name)
{
    unsigned int length = string_length(name);

    if (length == 0 || length > 11)
        return 0;

    for (unsigned int i = 0; i < length; i++)
    {
        if (name[i] < 33 || name[i] > 126)
            return 0;
    }

    return 1;
}

static int save_directory(void)
{
    unsigned short sector[256];

    for (int i = 0; i < 256; i++)
        sector[i] = 0;

    TFSDirectoryEntry* entries =
        (TFSDirectoryEntry*)sector;

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
        entries[i] = directory[i];

    return disk_write_sector(TFS_DIRECTORY_SECTOR, sector);
}

static int save_header(void)
{
    unsigned short sector[256];

    for (int i = 0; i < 256; i++)
        sector[i] = 0;

    TFSHeader* header = (TFSHeader*)sector;

    header->magic[0] = 'T';
    header->magic[1] = 'F';
    header->magic[2] = 'S';
    header->magic[3] = '1';

    header->version = TFS_VERSION;
    header->max_files = TFS_MAX_FILES;
    header->sectors_per_file = TFS_SECTORS_PER_FILE;
    header->data_start = TFS_DATA_START;
    header->total_sectors =
        TFS_DATA_START + TFS_MAX_FILES * TFS_SECTORS_PER_FILE;

    return disk_write_sector(TFS_HEADER_SECTOR, sector);
}

static int find_file(const char* name)
{
    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        if (directory[i].name[0] != '\0' &&
            string_equal(directory[i].name, name))
        {
            return (int)i;
        }
    }

    return -1;
}

static unsigned int file_sector(unsigned int index)
{
    return TFS_DATA_START +
           index * TFS_SECTORS_PER_FILE;
}

int tfs_is_mounted(void)
{
    return mounted;
}

unsigned int tfs_file_count(void)
{
    unsigned int count = 0;

    if (!mounted)
        return 0;

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        if (directory[i].name[0] != '\0')
            count++;
    }

    return count;
}

int tfs_format(void)
{
    unsigned short sector[256];

    char model[41];
    unsigned int disk_sectors;

    mounted = 0;

    if (!disk_identify(model, &disk_sectors))
        return 0;

    if (disk_sectors < TFS_DATA_START +
        TFS_MAX_FILES * TFS_SECTORS_PER_FILE)
        return 0;

    for (unsigned int i = 0; i < 256; i++)
        sector[i] = 0;

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        directory[i].name[0] = '\0';
        directory[i].size = 0;
    }

    if (!save_directory())
        return 0;

    if (!save_header())
        return 0;

    mounted = 1;

    return 1;
}

int tfs_mount(void)
{
    unsigned short sector[256];

    mounted = 0;

    if (!disk_read_sector(TFS_HEADER_SECTOR, sector))
        return 0;

    TFSHeader* header = (TFSHeader*)sector;

    if (header->magic[0] != 'T' ||
        header->magic[1] != 'F' ||
        header->magic[2] != 'S' ||
        header->magic[3] != '1')
        return 0;

    if (header->version != TFS_VERSION ||
        header->max_files != TFS_MAX_FILES ||
        header->sectors_per_file != TFS_SECTORS_PER_FILE ||
        header->data_start != TFS_DATA_START)
        return 0;

    if (!disk_read_sector(TFS_DIRECTORY_SECTOR, sector))
        return 0;

    TFSDirectoryEntry* entries =
        (TFSDirectoryEntry*)sector;

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        directory[i] = entries[i];

        if (directory[i].name[0] != '\0')
        {
            directory[i].name[11] = '\0';

            if (directory[i].size > TFS_FILE_SIZE)
                return 0;
        }
    }

    mounted = 1;

    return 1;
}

int tfs_get_file_info(
    unsigned int index,
    char* name,
    unsigned int* size)
{
    if (!mounted || index >= TFS_MAX_FILES)
        return 0;

    if (directory[index].name[0] == '\0')
        return 0;

    unsigned int i = 0;

    while (i < 12 && directory[index].name[i] != '\0')
    {
        name[i] = directory[index].name[i];
        i++;
    }

    name[i] = '\0';

    *size = directory[index].size;

    return 1;
}

int tfs_create_file(const char* name, const char* contents)
{
    unsigned short sector[256];

    if (!mounted || !valid_name(name))
        return 0;

    if (find_file(name) >= 0)
        return 0;

    unsigned int length = string_length(contents);

    if (length >= TFS_FILE_SIZE)
        return 0;

    int slot = -1;

    for (unsigned int i = 0; i < TFS_MAX_FILES; i++)
    {
        if (directory[i].name[0] == '\0')
        {
            slot = (int)i;
            break;
        }
    }

    if (slot < 0)
        return 0;

    for (unsigned int block = 0;
         block < TFS_SECTORS_PER_FILE;
         block++)
    {
        unsigned char* bytes = (unsigned char*)sector;

        for (unsigned int i = 0; i < 512; i++)
            bytes[i] = 0;

        for (unsigned int i = 0; i < 512; i++)
        {
            unsigned int position = block * 512 + i;

            if (position < length)
                bytes[i] = (unsigned char)contents[position];
        }

        if (!disk_write_sector(
            file_sector((unsigned int)slot) + block,
            sector))
            return 0;
    }

    unsigned int i = 0;

    while (name[i] != '\0')
    {
        directory[slot].name[i] = name[i];
        i++;
    }

    directory[slot].name[i] = '\0';
    directory[slot].size = length;

    if (!save_directory())
    {
        directory[slot].name[0] = '\0';
        directory[slot].size = 0;
        return 0;
    }

    return 1;
}

int tfs_read_file(
    const char* name,
    char* buffer,
    unsigned int capacity,
    unsigned int* size)
{
    unsigned short sector[256];

    if (!mounted)
        return 0;

    int slot = find_file(name);

    if (slot < 0)
        return 0;

    unsigned int length = directory[slot].size;

    if (capacity <= length)
        return 0;

    unsigned int copied = 0;

    for (unsigned int block = 0;
         block < TFS_SECTORS_PER_FILE && copied < length;
         block++)
    {
        if (!disk_read_sector(
            file_sector((unsigned int)slot) + block,
            sector))
            return 0;

        unsigned char* bytes = (unsigned char*)sector;

        for (unsigned int i = 0;
             i < 512 && copied < length;
             i++)
        {
            buffer[copied++] = (char)bytes[i];
        }
    }

    buffer[length] = '\0';
    *size = length;

    return 1;
}

int tfs_delete_file(const char* name)
{
    if (!mounted)
        return 0;

    int slot = find_file(name);

    if (slot < 0)
        return 0;

    directory[slot].name[0] = '\0';
    directory[slot].size = 0;

    if (!save_directory())
        return 0;

    return 1;
}
