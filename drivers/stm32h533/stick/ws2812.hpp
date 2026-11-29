/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/stick/ws2812.hpp
 * @brief     The WS2812B bit timing as SPI3 makes it, proved against the LED's limits at compile time.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-03
 *
 * Each bit of the stick is sent as one SPI frame of a few bits on MOSI: a run of ones, then zeros.
 * The checks below fail the build when a clock, the prescaler or a code changes so that a phase
 * leaves the WS2812B's window (docs/led-patterns.md, "The stick on the wire"). The arithmetic is in
 * 64 bits: it only runs inside the checks, so no 64-bit division reaches the image.
 */

#ifndef NEXUS_DRIVERS_STM32H533_STICK_WS2812_HPP
#define NEXUS_DRIVERS_STM32H533_STICK_WS2812_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::fbl::stm32h533::ws2812 {

/*
 * The kernel clock of SPI3, not the core clock: SPI3SEL = per_ck (RM0481 section 11.8.42),
 * CKPERSEL = hsi_ker_ck (reset value), the HSI at 64 MHz with HSIDIV = /2 (reset value). Moving
 * the core to the PLL does not change it; changing HSIDIV, CKPERSEL or SPI3SEL does.
 */
inline constexpr std::uint32_t spiKernelClockHz = 32000000U;

/*
 * The master baud rate prescaler of SPI3: MBR divides by 2, 4, ... 256 (RM0481, SPI_CFG1). /2 gives
 * 16 MHz, 62.5 ns per SPI bit: fine enough to put every phase inside the windows below. At /8 (250
 * ns) the high of a 0 was 500 ns, and the stick on the bench read some 0s as 1s.
 */
inline constexpr std::uint32_t baudPrescaler = 2U;

/* SPI bits per bit of the stick, which is the SPI frame size (DSIZE, 4 to 32 bits on SPI3). */
inline constexpr std::uint32_t spiBitsPerLedBit = 20U;

/* The two codes, most significant bit first: high for the run of ones, then low. A 0 is 5 ones
 * and 15 zeros, a 1 is 11 ones and 9 zeros. */
inline constexpr std::uint32_t codeZero = 0b11111000000000000000U;
inline constexpr std::uint32_t codeOne = 0b11111111111000000000U;

/* One bit of the stick per SPI frame, eight frames per byte. */
inline constexpr std::uint32_t bitsPerByte = 8U;

/* A low of at least this long latches the frame on the stick (newer WS2812B revisions). */
inline constexpr std::uint32_t latchNs = 300000U;

/* The limits of one phase, in nanoseconds, both included. */
struct Window {
    std::uint32_t minNs;
    std::uint32_t maxNs;
};

/*
 * The windows every LED the stick may carry accepts: the intersection of the WS2812B (0 is high 400
 * then low 850, 1 is high 800 then low 450, each within 150 ns), the WS2812B V5 (high of a 0 from
 * 220 to 380) and the SK6812 (0 is high 300 then low 900, 1 is high 600 then low 600, each within
 * 150 ns). The seller names both kinds (Nexus-Platform bom/parts/1.3-WS2812B-LED-Stick).
 */
inline constexpr Window zeroHigh{250U, 380U};
inline constexpr Window zeroLow{750U, 1000U};
inline constexpr Window oneHigh{650U, 750U};
inline constexpr Window oneLow{450U, 600U};

/* The field values SPI3 is programmed with, derived here so the driver cannot disagree. */

/* MBR: 0 for /2, 1 for /4, ... 7 for /256. Only meaningful for a power of two from 2 to 256. */
constexpr std::uint32_t mbrField(std::uint32_t prescaler) noexcept
{
    std::uint32_t field = 0U;
    std::uint32_t divisor = 2U;
    while ((divisor < prescaler) && (field < 7U)) {
        divisor *= 2U;
        ++field;
    }
    return field;
}

/* DSIZE: the number of bits in a frame, minus one (10011 is 20 bits). */
inline constexpr std::uint32_t dsizeField = spiBitsPerLedBit - 1U;

/* True for 2, 4, 8, ... 256: the divisors MBR can produce. */
constexpr bool isBaudPrescaler(std::uint32_t prescaler) noexcept
{
    bool found = false;
    for (std::uint32_t divisor = 2U; divisor <= 256U; divisor *= 2U) {
        if (divisor == prescaler) {
            found = true;
        }
    }
    return found;
}

/* The number of ones a code starts with, from its most significant bit. */
constexpr std::uint32_t highBits(std::uint32_t code) noexcept
{
    std::uint32_t count = 0U;
    bool counting = true;
    for (std::uint32_t bit = spiBitsPerLedBit; bit > 0U; --bit) {
        if (counting && (((code >> (bit - 1U)) & 1U) != 0U)) {
            ++count;
        } else {
            counting = false;
        }
    }
    return count;
}

/* True when the code is one pulse: at least one one, then only zeros, and nothing above the frame. */
constexpr bool isOnePulse(std::uint32_t code) noexcept
{
    const std::uint32_t ones = highBits(code);
    const std::uint32_t lowRun = spiBitsPerLedBit - ones;
    const std::uint32_t expected = ((1U << ones) - 1U) << lowRun;
    return (ones > 0U) && (lowRun > 0U) && (code == expected);
}

/* The time of a number of SPI bits. Multiplied before divided, in 64 bits: bits * 10^9 overflows 32. */
constexpr std::uint64_t spiBitsNs(std::uint32_t bits) noexcept
{
    const std::uint64_t spiClockHz = static_cast<std::uint64_t>(spiKernelClockHz) / baudPrescaler;
    return (static_cast<std::uint64_t>(bits) * 1000000000U) / spiClockHz;
}

constexpr std::uint64_t highNs(std::uint32_t code) noexcept
{
    return spiBitsNs(highBits(code));
}

constexpr std::uint64_t lowNs(std::uint32_t code) noexcept
{
    return spiBitsNs(spiBitsPerLedBit - highBits(code));
}

constexpr bool within(std::uint64_t ns, Window window) noexcept
{
    return (ns >= window.minNs) && (ns <= window.maxNs);
}

/* The settings SPI3 can be given. */
static_assert(isBaudPrescaler(baudPrescaler), "ws2812: MBR divides by a power of two from 2 to 256");
static_assert((mbrField(2U) == 0U) && (mbrField(8U) == 2U) && (mbrField(256U) == 7U),
              "ws2812: MBR is 000 for /2, 010 for /8, 111 for /256");
static_assert((spiBitsPerLedBit >= 4U) && (spiBitsPerLedBit <= 32U), "ws2812: DSIZE is 4 to 32 bits on SPI3");
static_assert((spiKernelClockHz % baudPrescaler) == 0U, "ws2812: the SPI clock is a whole number of hertz");

/* The codes: one pulse each, ending low, so a FIFO running dry stretches a low phase only. */
static_assert(isOnePulse(codeZero), "ws2812: the 0 code is ones then zeros");
static_assert(isOnePulse(codeOne), "ws2812: the 1 code is ones then zeros");
static_assert((codeZero & 1U) == 0U, "ws2812: the 0 code ends low");
static_assert((codeOne & 1U) == 0U, "ws2812: the 1 code ends low");

/* The four phases against the WS2812B. */
static_assert(within(highNs(codeZero), zeroHigh), "ws2812: the high of a 0 is out of its window");
static_assert(within(lowNs(codeZero), zeroLow), "ws2812: the low of a 0 is out of its window");
static_assert(within(highNs(codeOne), oneHigh), "ws2812: the high of a 1 is out of its window");
static_assert(within(lowNs(codeOne), oneLow), "ws2812: the low of a 1 is out of its window");

/*
 * The time a number of bytes takes on the wire: the time write() blocks for. main pins it for the
 * 24 bytes of the stick, because a change of it is a change of what the CAN receive FIFO has to
 * cover while the stick is written.
 */
constexpr std::uint64_t bytesNs(std::size_t bytes) noexcept
{
    return spiBitsNs(static_cast<std::uint32_t>(bytes) * bitsPerByte * spiBitsPerLedBit);
}

}  /* namespace nexus::fbl::stm32h533::ws2812 */

#endif
