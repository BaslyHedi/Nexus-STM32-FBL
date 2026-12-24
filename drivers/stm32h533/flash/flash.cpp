/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/flash/flash.cpp
 * @brief     The flash: erase a sector, write 16 bytes, read a word, none of them waiting.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-07, SW-09
 *
 * RM0481 Rev 5, sections 7.3.5 (write), 7.3.6 (erase) and 7.9.10 (ECC). The control register must
 * not be written while BSY is set: that stalls the bus. So the caller starts an operation only when
 * busy() is false. The wait states of reset fit the 32 MHz of the core.
 */

#include "stm32h533/flash/flash.hpp"

#include "nexus_stm32/memory_map.h"
#include "stm32h533xx.h"

namespace {

/* Set by the NMI, read and cleared by the main code. */
volatile bool readError = false;

}  /* namespace */

/* The name the vector table uses. With C linkage, outside the namespace. */
extern "C" void NMI_Handler() noexcept;

extern "C" void NMI_Handler() noexcept
{
    /* The only NMI the FBL enables: the clock security system is off. */
    while ((FLASH->ECCDETR & FLASH_ECCR_ECCD) == 0U) {
    }
    /* Cleared by writing 1. The read that failed goes on with the data as it is. */
    FLASH->ECCDETR = FLASH_ECCR_ECCD;
    readError = true;
    __DSB();
}

namespace nexus::fbl::stm32h533 {

namespace {

/* The two words that open the control register, RM0481 section 7.6.7. */
constexpr std::uint32_t key1 = 0x45670123U;
constexpr std::uint32_t key2 = 0xCDEF89ABU;

constexpr std::uint32_t errorFlags = FLASH_SR_WRPERR | FLASH_SR_PGSERR | FLASH_SR_STRBERR | FLASH_SR_INCERR;
constexpr std::uint32_t clearFlags = FLASH_CCR_CLR_EOP | FLASH_CCR_CLR_WRPERR | FLASH_CCR_CLR_PGSERR |
                                     FLASH_CCR_CLR_STRBERR | FLASH_CCR_CLR_INCERR;
constexpr std::uint32_t wordsPerWrite = NEXUS_FLASH_WRITE_LENGTH / 4U;

/* Opening a register that is already open would lock it until the next reset. */
void prepare()
{
    if ((FLASH->NSCR & FLASH_CR_LOCK) != 0U) {
        FLASH->NSKEYR = key1;
        FLASH->NSKEYR = key2;
    }
    FLASH->NSCCR = clearFlags;
}

}  /* namespace */

void Flash::startErase(std::uint32_t address)
{
    const std::uint32_t offset = address - NEXUS_FLASH_ORIGIN;
    const std::uint32_t bank = (offset >= NEXUS_FLASH_BANK_LENGTH) ? FLASH_CR_BKSEL : 0U;
    const std::uint32_t sector = (offset % NEXUS_FLASH_BANK_LENGTH) / NEXUS_FLASH_SECTOR_LENGTH;

    prepare();
    const std::uint32_t request = bank | FLASH_CR_SER | (sector << FLASH_CR_SNB_Pos);
    FLASH->NSCR = request;
    FLASH->NSCR = request | FLASH_CR_START;
    __DSB();
}

void Flash::startWrite(std::uint32_t address, const std::uint8_t* bytes)
{
    prepare();
    FLASH->NSCR = FLASH_CR_PG;
    volatile std::uint32_t* const target = reinterpret_cast<volatile std::uint32_t*>(address);
    /* The fourth word fills the write buffer and starts the write. */
    for (std::uint32_t index = 0U; index < wordsPerWrite; ++index) {
        const std::uint8_t* const source = &bytes[index * 4U];
        target[index] = static_cast<std::uint32_t>(source[0]) | (static_cast<std::uint32_t>(source[1]) << 8U) |
                        (static_cast<std::uint32_t>(source[2]) << 16U) |
                        (static_cast<std::uint32_t>(source[3]) << 24U);
    }
    __DSB();
}

bool Flash::busy()
{
    return (FLASH->NSSR & (FLASH_SR_BSY | FLASH_SR_WBNE | FLASH_SR_DBNE)) != 0U;
}

bool Flash::failed()
{
    return (FLASH->NSSR & errorFlags) != 0U;
}

std::uint32_t Flash::read(std::uint32_t address)
{
    return *reinterpret_cast<const volatile std::uint32_t*>(address);
}

bool Flash::takeReadError()
{
    /* The reads before this call have ended, and with them their NMI. */
    __DSB();
    __ISB();
    const bool error = readError;
    readError = false;
    return error;
}

}  /* namespace nexus::fbl::stm32h533 */
