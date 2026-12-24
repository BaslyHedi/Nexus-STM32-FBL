/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/fdcan/fdcan.hpp
 * @brief     FDCAN2 on PB12 and PB13: classic CAN, 29-bit identifiers, polled.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-14, SW-19
 *
 * Received frames wait in a FIFO of three. At 500 kbit/s a full frame takes about 0.26 ms, so the
 * main loop has to call receive() at least every 0.78 ms while a transfer arrives. Its longest
 * wait is a write of the LED stick, 0.24 ms. Frames that the filter refuses do not use the FIFO.
 */

#ifndef NEXUS_DRIVERS_STM32H533_FDCAN_FDCAN_HPP
#define NEXUS_DRIVERS_STM32H533_FDCAN_FDCAN_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::fbl::stm32h533 {

struct Fdcan {
    /* Joins the bus. The crystal must be ready. Accepts the frames whose identifier equals
     * filterId in each bit set in filterMask. */
    static void init(std::uint32_t filterId, std::uint32_t filterMask);

    /* The requirements of src/port/port.hpp. */
    static bool transmit(std::uint32_t id, const std::uint8_t* data, std::size_t size);
    static bool receive(std::uint32_t& id, std::uint8_t* data, std::size_t& size);
    static void cancel();

    /* True when the controller has sent each frame it took. */
    static bool idle();
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
