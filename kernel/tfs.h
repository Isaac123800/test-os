#ifndef TFS_H
#define TFS_H

int tfs_format(void);
int tfs_mount(void);
int tfs_is_mounted(void);

unsigned int tfs_file_count(void);

int tfs_get_file_info(
    unsigned int index,
    char* name,
    unsigned int* size
);

int tfs_create_file(const char* name, const char* contents);

int tfs_read_file(
    const char* name,
    char* buffer,
    unsigned int capacity,
    unsigned int* size
);

int tfs_delete_file(const char* name);

#endif
