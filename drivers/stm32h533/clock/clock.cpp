/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/clock/clock.cpp
 * @brief     The 24 MHz crystal, the kernel clock of the FDCAN.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-14, SW-19
 *
 * X3 on the Nucleo, on PF0 and PF1 (UM3121 section 10.2). HSEBYP and HSEEXT stay 0: a crystal and
 * not an external clock.
 */

#include "stm32h533/clock/clock.hpp"

#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

void Clock::startCrystal()
{
    RCC->CR |= RCC_CR_HSEON;
}

bool Clock::crystalReady()
{
    return (RCC->CR & RCC_CR_HSERDY) != 0U;
}

}  /* namespace nexus::fbl::stm32h533 */
