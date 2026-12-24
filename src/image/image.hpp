/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/image/image.hpp
 * @brief     Reads the version record of an image and checks that the image is valid.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-08, SW-11, SW-17
 *
 * An image is valid when:
 *   1. the length in its record is a multiple of the flash write unit, holds the record, and fits;
 *   2. the CRC over that length matches the one in the record;
 *   3. its vector table can be started: a stack in the SRAM and a reset handler inside the image.
 *
 * The check runs in steps of a few words, so that the main loop keeps serving the bus.
 */

#ifndef NEXUS_SRC_IMAGE_IMAGE_HPP
#define NEXUS_SRC_IMAGE_IMAGE_HPP

#include <cstddef>
#include <cstdint>

#include "nexus_stm32/image_record.h"
#include "nexus_stm32/memory_map.h"
#include "port/port.hpp"

namespace nexus::fbl::image {

inline constexpr std::size_t versionLength = NEXUS_RECORD_STRING_LENGTH;

/* The version string of an image. A size of 0: no image, or no record. */
struct Version {
    std::uint8_t text[versionLength] = {};
    std::size_t size = 0U;
};

/* The major or the minor number: two digits of the string, 0 without a version. */
constexpr std::uint8_t versionNumber(const Version& version, std::size_t offset) noexcept
{
    std::uint8_t number = 0U;
    if (version.size == versionLength) {
        number = static_cast<std::uint8_t>(((version.text[offset] - std::uint8_t{'0'}) * 10) +
                                           (version.text[offset + 1U] - std::uint8_t{'0'}));
    }
    return number;
}

/* The string of the record at the start address of an image: letters, digits, "_" and "-", its full
 * length, then a NUL. Anything else, such as erased flash, gives a version of size 0. */
template <class Flash>
Version readVersion(std::uint32_t imageAddress) noexcept
{
    static_assert(port::isFlash<Flash>, "readVersion: Flash does not meet src/port/port.hpp");

    constexpr std::uint32_t recordOffset = NEXUS_VERSION_OFFSET + NEXUS_RECORD_STRING_OFFSET;
    Version version;
    bool valid = true;
    for (std::size_t index = 0U; index <= versionLength; ++index) {
        const std::uint32_t offset = recordOffset + static_cast<std::uint32_t>(index);
        const std::uint32_t word = Flash::read(imageAddress + (offset & ~3U));
        const std::uint8_t byte = static_cast<std::uint8_t>((word >> (8U * (offset & 3U))) & 0xFFU);
        if (index == versionLength) {
            valid = valid && (byte == 0U);
        } else {
            const bool digit = (byte >= '0') && (byte <= '9');
            const bool letter = ((byte >= 'A') && (byte <= 'Z')) || ((byte >= 'a') && (byte <= 'z'));
            const bool numberPlace = ((index >= NEXUS_RECORD_MAJOR_OFFSET) && (index < NEXUS_RECORD_MAJOR_OFFSET + 2)) ||
                                     ((index >= NEXUS_RECORD_MINOR_OFFSET) && (index < NEXUS_RECORD_MINOR_OFFSET + 2));
            valid = valid && (numberPlace ? digit : (digit || letter || (byte == '_') || (byte == '-')));
            version.text[index] = byte;
        }
    }
    const bool readable = !Flash::takeReadError();
    version.size = (valid && readable) ? versionLength : 0U;
    return version;
}

template <class Flash, class Crc>
class Check {
    static_assert(port::isFlash<Flash>, "Check: Flash does not meet src/port/port.hpp");
    static_assert(port::isCrc<Crc>, "Check: Crc does not meet src/port/port.hpp");

public:
    /* Starts the check of the image at an address, which may take up to available bytes. */
    void start(std::uint32_t address, std::uint32_t available) noexcept
    {
        address_ = address;
        offset_ = 0U;
        static_cast<void>(Flash::takeReadError());
        length_ = Flash::read(address + lengthOffset);
        const bool plausible = (length_ >= smallestImage) && (length_ <= available) &&
                               ((length_ % NEXUS_FLASH_WRITE_LENGTH) == 0U);
        running_ = plausible;
        valid_ = false;
        Crc::start();
    }

    /* Checks the next part. True while there is more to do. */
    bool step() noexcept
    {
        if (running_) {
            for (std::uint32_t count = 0U; (count < wordsPerStep) && (offset_ < length_); ++count) {
                const bool ownField = (offset_ == lengthOffset) || (offset_ == crcOffset);
                Crc::add(ownField ? 0xFFFFFFFFU : Flash::read(address_ + offset_));
                offset_ += 4U;
            }
            if (offset_ >= length_) {
                const bool crcMatches = Crc::value() == Flash::read(address_ + crcOffset);
                valid_ = crcMatches && startable() && !Flash::takeReadError();
                running_ = false;
            }
        }
        return running_;
    }

    bool valid() const noexcept { return valid_; }

private:
    static constexpr std::uint32_t lengthOffset = NEXUS_VERSION_OFFSET + NEXUS_RECORD_IMAGE_LENGTH_OFFSET;
    static constexpr std::uint32_t crcOffset = NEXUS_VERSION_OFFSET + NEXUS_RECORD_IMAGE_CRC_OFFSET;
    static constexpr std::uint32_t smallestImage = NEXUS_VERSION_OFFSET + NEXUS_VERSION_SIZE;
    /* 1 KB a step: well under 1 ms at 32 MHz, the time the CAN receive FIFO covers. */
    static constexpr std::uint32_t wordsPerStep = 256U;

    bool startable() const noexcept
    {
        const std::uint32_t stack = Flash::read(address_);
        const std::uint32_t reset = Flash::read(address_ + 4U);
        const bool stackInSram = (stack > NEXUS_SRAM_ORIGIN) &&
                                 (stack <= (static_cast<std::uint32_t>(NEXUS_SRAM_ORIGIN) + NEXUS_SRAM_ALL_LENGTH)) &&
                                 ((stack % 8U) == 0U);
        /* Bit 0 of a handler address is 1: Thumb code. */
        const bool resetInImage = ((reset & 1U) == 1U) && (reset > address_) && (reset < (address_ + length_));
        return stackInSram && resetInImage;
    }

    std::uint32_t address_ = 0U;
    std::uint32_t length_ = 0U;
    std::uint32_t offset_ = 0U;
    bool running_ = false;
    bool valid_ = false;
};

}  /* namespace nexus::fbl::image */

#endif
