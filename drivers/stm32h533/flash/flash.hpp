/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/flash/flash.hpp
 * @brief     The flash: erase a sector, write 16 bytes, read a word, none of them waiting.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-07, SW-09
 *
 * The code runs from the SRAM (SW-07), so an operation on either bank stalls nothing but a read of
 * that same bank.
 *
 * A write cut by a power loss can leave a word that the error correction cannot repair. Reading it
 * raises an NMI. The handler is here: it notes the error, and takeReadError() reports it. Without
 * it the start-up code would stop in its fault handler, at each start, until the ST-LINK helps.
 */

#ifndef NEXUS_DRIVERS_STM32H533_FLASH_FLASH_HPP
#define NEXUS_DRIVERS_STM32H533_FLASH_FLASH_HPP

#include <cstdint>

namespace nexus::fbl::stm32h533 {

/* The requirements of src/port/port.hpp. */
struct Flash {
    static void startErase(std::uint32_t address);
    static void startWrite(std::uint32_t address, const std::uint8_t* bytes);
    static bool busy();
    static bool failed();
    static std::uint32_t read(std::uint32_t address);
    static bool takeReadError();
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
