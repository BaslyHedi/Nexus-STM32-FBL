/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/system/system.cpp
 * @brief     The device as a whole: its unique ID, a reset, the jump to an application.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-18
 *
 * The stack pointer and the branch are one asm statement: once the stack has moved, the compiler
 * must not use it for anything of this function.
 */

#include "stm32h533/system/system.hpp"

#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

void System::uniqueId(std::uint8_t (&id)[16])
{
    constexpr std::uint32_t uniqueIdWords = 3U;
    const volatile std::uint32_t* const source = reinterpret_cast<const volatile std::uint32_t*>(UID_BASE);
    for (std::uint32_t index = 0U; index < 16U; ++index) {
        const std::uint32_t word = index / 4U;
        id[index] = (word < uniqueIdWords)
                        ? static_cast<std::uint8_t>((source[word] >> (8U * (index % 4U))) & 0xFFU)
                        : std::uint8_t{0U};
    }
}

void System::reset()
{
    NVIC_SystemReset();
}

void System::jump(std::uint32_t vectorTable)
{
    const volatile std::uint32_t* const table = reinterpret_cast<const volatile std::uint32_t*>(vectorTable);
    const std::uint32_t stack = table[0];
    const std::uint32_t entry = table[1];

    SCB->VTOR = vectorTable;
    __DSB();
    __ISB();
    asm volatile(
        "msr msp, %[stack]\n\t"
        "bx %[entry]\n\t"
        :
        : [stack] "r"(stack), [entry] "r"(entry)
        : "memory");
    __builtin_unreachable();
}

}  /* namespace nexus::fbl::stm32h533 */
