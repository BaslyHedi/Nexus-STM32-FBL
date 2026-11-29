/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/stick/stick.hpp
 * @brief     The WS2812B LED stick on PC12, driven by SPI3 MOSI.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22
 *
 * write() takes the bytes as they go on the wire, green, red, blue, LED 1 first, and blocks until
 * the last of them is on the wire (bytesNs in ws2812.hpp, and two frames more). The stick latches
 * a frame after a low of 300 us: write() must not be called again sooner. The patterns step at
 * 100 ms at most.
 */

#ifndef NEXUS_DRIVERS_STM32H533_STICK_STICK_HPP
#define NEXUS_DRIVERS_STM32H533_STICK_STICK_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::fbl::stm32h533 {

struct Stick {
    static void init();
    static void write(const std::uint8_t* bytes, std::size_t count);
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
