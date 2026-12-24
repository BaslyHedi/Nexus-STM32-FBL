/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/backup/backup.cpp
 * @brief     The hand-off record in the backup SRAM: read once, then cleared.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-10
 *
 * RM0481: the clock is RCC_AHB1ENR.BKPRAMEN, the write access PWR_DBPCR.DBP.
 */

#include "stm32h533/backup/backup.hpp"

#include "nexus_stm32/memory_map.h"
#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

void Backup::take(std::uint32_t* words, std::size_t count)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_BKPRAMEN;
    static_cast<void>(RCC->AHB1ENR);
    PWR->DBPCR |= PWR_DBPCR_DBP;
    while ((PWR->DBPCR & PWR_DBPCR_DBP) == 0U) {
    }

    volatile std::uint32_t* const record = reinterpret_cast<volatile std::uint32_t*>(NEXUS_HANDOFF_ORIGIN);
    for (std::size_t index = 0U; index < count; ++index) {
        words[index] = record[index];
    }
    record[0] = 0U;
    /* The write reaches the memory before its clock stops. */
    static_cast<void>(record[0]);
    __DSB();

    PWR->DBPCR &= ~PWR_DBPCR_DBP;
    RCC->AHB1ENR &= ~RCC_AHB1ENR_BKPRAMEN;
}

}  /* namespace nexus::fbl::stm32h533 */
