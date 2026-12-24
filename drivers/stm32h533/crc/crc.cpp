/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/crc/crc.cpp
 * @brief     The CRC unit, set to the CRC-32 of zlib.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-17
 *
 * The polynomial and the initial value are the reset values of POL and INIT.
 */

#include "stm32h533/crc/crc.hpp"

#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

void Crc::start()
{
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    static_cast<void>(RCC->AHB1ENR);
    /* REV_IN 11 reflects each word, which puts bit 0 of its lowest byte first. */
    CRC->CR = CRC_CR_REV_IN | CRC_CR_REV_OUT | CRC_CR_RESET;
}

void Crc::add(std::uint32_t word)
{
    CRC->DR = word;
}

std::uint32_t Crc::value()
{
    return ~CRC->DR;
}

void Crc::stop()
{
    CRC->CR = CRC_CR_RESET;
    RCC->AHB1ENR &= ~RCC_AHB1ENR_CRCEN;
}

}  /* namespace nexus::fbl::stm32h533 */
