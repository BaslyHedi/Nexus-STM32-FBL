/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/backup/backup.hpp
 * @brief     The hand-off record in the backup SRAM: read once, then cleared.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-10
 *
 * Read and written by whole words: the ECC of the backup SRAM covers 32 bits.
 */

#ifndef NEXUS_DRIVERS_STM32H533_BACKUP_BACKUP_HPP
#define NEXUS_DRIVERS_STM32H533_BACKUP_BACKUP_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::fbl::stm32h533 {

struct Backup {
    /* Copies the first words of the record, clears its first word, the magic, and closes the
     * backup SRAM again, as it is out of reset. */
    static void take(std::uint32_t* words, std::size_t count);
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
