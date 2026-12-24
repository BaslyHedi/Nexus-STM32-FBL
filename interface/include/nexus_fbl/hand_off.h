/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      interface/include/nexus_fbl/hand_off.h
 * @brief     The record with which the application hands a software-update request to the FBL.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-10, SW-14, SW-18
 *
 * The application fills the record, writes it to NEXUS_HANDOFF_ORIGIN word by word and resets.
 * Before that it enables the clock of the backup SRAM (RCC_AHB1ENR.BKPRAMEN) and the write access
 * to the backup domain (PWR_DBPCR.DBP). The FBL clears the magic once it has read the record.
 *
 * crc: the CRC-32 of zlib over each byte before it.
 */

#ifndef NEXUS_FBL_HAND_OFF_H
#define NEXUS_FBL_HAND_OFF_H

#include <stdint.h>

/* "NXHO" in a memory dump. */
#define NEXUS_HANDOFF_MAGIC 0x4F48584EUL
#define NEXUS_HANDOFF_PATH_CAPACITY 256

typedef struct {
    uint32_t magic;
    uint8_t server_node_id;                    /* the node that sent the request, and serves the file */
    uint8_t path_length;                       /* 1 to 255 */
    uint8_t reserved[2];                       /* 0 */
    uint8_t path[NEXUS_HANDOFF_PATH_CAPACITY]; /* the parameter of the request, 0 after path_length */
    uint32_t crc;
} nexus_hand_off_t;

#endif
