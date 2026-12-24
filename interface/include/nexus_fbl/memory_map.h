/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      interface/include/nexus_fbl/memory_map.h
 * @brief     The memory map of the STM32H533RE: the one place where its values are written.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-09, SW-10, SW-11, SW-12
 *
 * Read by the C and C++ code of the FBL and of the application, and by the C preprocessor that
 * makes memory_map.ld. So the values are plain hexadecimal: no C suffix, which ld rejects, and no
 * ld suffix, which C rejects. Sector layout: RM0481 Rev 5, Table 53.
 *
 * Flash: 512 KB in two banks of 32 sectors of 8 KB, contiguous. No bank swap. A read from a bank
 * stalls while that bank is written or erased, and one operation runs at a time on the whole flash.
 *
 *   sectors   0-15  0x08000000  128 KB  FBL            bank 1
 *   sector      16  0x08020000    8 KB  CFG            bank 1
 *   sectors  17-22  0x08022000   48 KB  NvM            bank 1
 *   sectors  23-31  0x0802E000   72 KB  reserve        bank 1, not claimed
 *   sectors  32-63  0x08040000  256 KB  application    bank 2, all of it
 */

#ifndef NEXUS_FBL_MEMORY_MAP_H
#define NEXUS_FBL_MEMORY_MAP_H

/* The flash, its erase unit and its write unit. */
#define NEXUS_FLASH_ORIGIN 0x08000000
#define NEXUS_FLASH_BANK_LENGTH 0x00040000
#define NEXUS_FLASH_SECTOR_LENGTH 0x00002000
#define NEXUS_FLASH_WRITE_LENGTH 0x10

#define NEXUS_FBL_FLASH_ORIGIN 0x08000000
#define NEXUS_FBL_FLASH_LENGTH 0x00020000

#define NEXUS_CFG_FLASH_ORIGIN 0x08020000
#define NEXUS_CFG_FLASH_LENGTH 0x00002000

#define NEXUS_NVM_FLASH_ORIGIN 0x08022000
#define NEXUS_NVM_FLASH_LENGTH 0x0000C000

#define NEXUS_RESERVE_FLASH_ORIGIN 0x0802E000
#define NEXUS_RESERVE_FLASH_LENGTH 0x00012000

#define NEXUS_APP_FLASH_ORIGIN 0x08040000
#define NEXUS_APP_FLASH_LENGTH 0x00040000

/* The version record, at the same offset in each image (SW-11). Its fields: image_record.h. */
#define NEXUS_VERSION_OFFSET 0x400
#define NEXUS_VERSION_SIZE 0x40

/* SRAM1, the only one the FBL uses. SRAM2 (80 KB, ECC) and SRAM3 (64 KB) follow it, for the
 * application. NEXUS_SRAM_ALL_LENGTH is the three together. */
#define NEXUS_SRAM_ORIGIN 0x20000000
#define NEXUS_SRAM_LENGTH 0x00020000
#define NEXUS_SRAM_ALL_LENGTH 0x00044000

/* Backup SRAM: kept over a system reset. The hand-off record is at its start (hand_off.h). */
#define NEXUS_BKPSRAM_ORIGIN 0x40036400
#define NEXUS_BKPSRAM_LENGTH 0x800
#define NEXUS_HANDOFF_ORIGIN 0x40036400
#define NEXUS_HANDOFF_LENGTH 0x200

#endif
