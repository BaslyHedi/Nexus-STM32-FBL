/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/system/system.hpp
 * @brief     The device as a whole: its unique ID, a reset, the jump to an application.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-18
 *
 */

#ifndef NEXUS_DRIVERS_STM32H533_SYSTEM_SYSTEM_HPP
#define NEXUS_DRIVERS_STM32H533_SYSTEM_SYSTEM_HPP

#include <cstdint>

namespace nexus::fbl::stm32h533 {

struct System {
    /* The 96-bit unique ID of the chip in the first 12 bytes, zeros in the last four. */
    static void uniqueId(std::uint8_t (&id)[16]);

    [[noreturn]] static void reset();

    /* Starts the image whose vector table is at the address, as the core would after a reset. Only
     * from the start of main: no interrupt enabled, no peripheral left on. */
    [[noreturn]] static void jump(std::uint32_t vectorTable);
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
