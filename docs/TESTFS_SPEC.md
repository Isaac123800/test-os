# testFS 1.0 Specification

## General
- Name: testFS
- Version: 1.0
- Sector size: 512 bytes
- Cluster size: 4 sectors
- Custom filesystem, incompatible with FAT32

## Disk layout
1. Superblock
2. Cluster allocation table
3. Data region

## Superblock
- Magic: TESTFS01
- Version
- Sector size
- Cluster size
- Total clusters
- Allocation table location
- Data region location
- Root directory cluster

## Allocation
- 32-bit cluster entries
- 0 = free cluster
- 0xFFFFFFFF = end of cluster chain
- Other values = next cluster

## Directory entries
- Filename
- Extension
- Entry type
- Starting cluster
- File size
- Attributes

## Initial features
- Format
- Mount
- Create files
- Read files
- Write files
- Delete files
- Create directories
- List directories

## Design goals
- Independent of hardware drivers
- Independent of the kernel
- Expandable for future desktop support
