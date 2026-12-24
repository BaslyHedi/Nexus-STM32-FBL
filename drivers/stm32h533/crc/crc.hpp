/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/crc/crc.hpp
 * @brief     The CRC unit, set to the CRC-32 of zlib.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-17
 *
 * Polynomial 0x04C11DB7, initial value and final XOR 0xFFFFFFFF, input and output reflected: what
 * Python's zlib.crc32 computes. A word counts as its four bytes, the lowest first.
 */

#ifndef NEXUS_DRIVERS_STM32H533_CRC_CRC_HPP
#define NEXUS_DRIVERS_STM32H533_CRC_CRC_HPP

#include <cstdint>

namespace nexus::fbl::stm32h533 {

/* The requirements of src/port/port.hpp. */
struct Crc {
    static void start();
    static void add(std::uint32_t word);
    static std::uint32_t value();
    /* The unit as it is out of reset, for the application. */
    static void stop();
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
