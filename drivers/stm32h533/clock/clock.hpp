/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/clock/clock.hpp
 * @brief     The 24 MHz crystal, the kernel clock of the FDCAN.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-14, SW-19
 *
 * The core stays on the internal oscillator (HSI, 32 MHz): the crystal feeds only the CAN. It takes
 * about 2 ms to start (DS14539). The caller polls, so a crystal that does not start leaves the FBL
 * running without a bus, and not stuck.
 */

#ifndef NEXUS_DRIVERS_STM32H533_CLOCK_CLOCK_HPP
#define NEXUS_DRIVERS_STM32H533_CLOCK_CLOCK_HPP

#include <cstdint>

namespace nexus::fbl::stm32h533 {

struct Clock {
    /* The core and bus clock out of reset: HSI at 64 MHz, HSIDIV 2 (RM0481 section 11.4.2). */
    static constexpr std::uint32_t coreHz = 32000000U;

    static void startCrystal();
    static bool crystalReady();
};

}  /* namespace nexus::fbl::stm32h533 */

#endif
