/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      tests/fakes/images.hpp
 * @brief     Images for the tests, stamped as stamp_image.py of Nexus-Common does.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-17
 */

#ifndef NEXUS_TESTS_FAKES_IMAGES_HPP
#define NEXUS_TESTS_FAKES_IMAGES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fakes/fakes.hpp"
#include "nexus_stm32/image_record.h"

namespace nexus::fbl::tests {

using Image = std::vector<std::uint8_t>;

inline void putWord(Image& image, std::size_t at, std::uint32_t value)
{
    for (std::size_t i = 0U; i < 4U; ++i) {
        image.at(at + i) = static_cast<std::uint8_t>(value >> (8U * i));
    }
}

inline std::uint32_t crcOf(const Image& image)
{
    FakeCrc::start();
    for (std::size_t at = 0U; at < image.size(); at += 4U) {
        FakeCrc::add(static_cast<std::uint32_t>(image[at]) | (static_cast<std::uint32_t>(image[at + 1U]) << 8U) |
                     (static_cast<std::uint32_t>(image[at + 2U]) << 16U) |
                     (static_cast<std::uint32_t>(image[at + 3U]) << 24U));
    }
    return FakeCrc::value();
}

/* A valid image. size: a multiple of 16, at least 0x440. */
inline Image makeImage(std::size_t size, const std::string& version = "APP_Nexus_v1_01-02-03",
                       std::uint32_t stack = 0x20001000U, std::uint32_t reset = 0x08040421U)
{
    Image image(size);
    for (std::size_t i = 0U; i < size; ++i) {
        image[i] = static_cast<std::uint8_t>((i * 31U) >> 3U);
    }
    putWord(image, 0U, stack);
    putWord(image, 4U, reset);
    for (std::size_t i = 0U; i < NEXUS_VERSION_SIZE; ++i) {
        image[NEXUS_VERSION_OFFSET + i] = 0xFFU;
    }
    for (std::size_t i = 0U; i < version.size(); ++i) {
        image[NEXUS_VERSION_OFFSET + i] = static_cast<std::uint8_t>(version[i]);
    }
    image[NEXUS_VERSION_OFFSET + version.size()] = 0U;
    const std::uint32_t crc = crcOf(image);
    putWord(image, NEXUS_VERSION_OFFSET + NEXUS_RECORD_IMAGE_LENGTH_OFFSET, static_cast<std::uint32_t>(size));
    putWord(image, NEXUS_VERSION_OFFSET + NEXUS_RECORD_IMAGE_CRC_OFFSET, crc);
    return image;
}

/* Puts an image into the fake flash without an operation, as if it had been there before. */
inline void install(const Image& image, std::uint32_t address = NEXUS_APP_FLASH_ORIGIN)
{
    for (std::size_t i = 0U; i < image.size(); ++i) {
        FakeFlash::memory.at(address - NEXUS_FLASH_ORIGIN + i) = image[i];
    }
}

inline bool installed(const Image& image)
{
    bool same = true;
    for (std::size_t i = 0U; i < image.size(); ++i) {
        same = same && (FakeFlash::memory.at(NEXUS_APP_FLASH_ORIGIN - NEXUS_FLASH_ORIGIN + i) == image[i]);
    }
    return same;
}

}  /* namespace nexus::fbl::tests */

#endif
