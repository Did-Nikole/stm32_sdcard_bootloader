/**
 * @file fat_fs.h
 * @brief Minimal FAT16 / FAT32 root-directory reader & lowercase serial backup rename helper.
 *
 * Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
 * Licensed under the MIT License (Attribution Required).
 */

#ifndef FAT_FS_H
#define FAT_FS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t  is_fat32;
    uint32_t part_lba;
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_dir_lba;
    uint32_t root_dir_sectors;
    uint32_t root_cluster;
    uint32_t sectors_per_cluster;
    uint32_t total_clusters;
} FatVolume_t;

typedef struct {
    const FatVolume_t *vol;
    uint32_t first_cluster;
    uint32_t cur_cluster;
    uint32_t cur_offset;
    uint32_t file_size;
    uint32_t dir_entry_lba;
    uint16_t dir_entry_offset;
} FatFile_t;

bool fat_mount(FatVolume_t *vol);
bool fat_open_root_file(const FatVolume_t *vol, const char name11[11], FatFile_t *file_out);
bool fat_root_file_exists(const FatVolume_t *vol, const char name11[11]);
bool fat_seek(FatFile_t *f, uint32_t offset);
bool fat_read(FatFile_t *f, uint8_t *dst, uint32_t len, uint32_t *br_out);

/**
 * @brief Rename an open root-directory file in place with lowercase FAT NTRes flags (0x18).
 */
bool fat_rename_root_file_lower(FatFile_t *f, const char new_name11[11]);

/**
 * @brief Rename firmware.upd to lowercase firmware.bak, or firmware.b01..firmware.b99 on conflict.
 */
bool fat_rename_to_unique_backup(FatFile_t *f, const char base8[8]);

#endif /* FAT_FS_H */
