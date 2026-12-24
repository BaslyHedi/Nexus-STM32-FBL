/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      interface/include/nexus_fbl/image_record.h
 * @brief     The fields of the version record that a reader of an image needs, as offsets.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-08, SW-11, SW-17
 *
 * The record is at NEXUS_VERSION_OFFSET (memory_map.h) in each image. The build leaves the length
 * and the CRC at 0xFFFFFFFF; tools/stamp_image.py writes them. An image without them is not valid.
 *
 * Both are little-endian 32-bit words. The length is the whole image, from its first byte, a
 * multiple of NEXUS_FLASH_WRITE_LENGTH. The CRC is the CRC-32 of zlib over that length, with the
 * eight bytes of the two fields themselves counted as 0xFF.
 */

#ifndef NEXUS_FBL_IMAGE_RECORD_H
#define NEXUS_FBL_IMAGE_RECORD_H

/* The version string, "APP_Nexus_v1_00-01-00", its length without the NUL. */
#define NEXUS_RECORD_STRING_OFFSET 0
#define NEXUS_RECORD_STRING_LENGTH 21
/* Where the two digits of the major and of the minor version start in the string. */
#define NEXUS_RECORD_MAJOR_OFFSET 13
#define NEXUS_RECORD_MINOR_OFFSET 16

#define NEXUS_RECORD_IMAGE_LENGTH_OFFSET 24
#define NEXUS_RECORD_IMAGE_CRC_OFFSET 28

#endif
