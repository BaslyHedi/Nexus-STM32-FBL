/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      tests/image_tests.cpp
 * @brief     Host tests of the image check, the version record and the hand-off record.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-10, SW-17, SW-22
 */

#include <doctest/doctest.h>

#include <iterator>
#include <string>

#include "boot/hand_off.hpp"
#include "fakes/fakes.hpp"
#include "fakes/images.hpp"
#include "image/image.hpp"
#include "nexus_stm32_reference/hand_off.h"

using namespace nexus::fbl;
using namespace nexus::fbl::tests;

namespace {

bool isValid(std::uint32_t available = NEXUS_APP_FLASH_LENGTH)
{
    image::Check<FakeFlash, FakeCrc> check;
    check.start(NEXUS_APP_FLASH_ORIGIN, available);
    while (check.step()) {
    }
    return check.valid();
}

}  /* namespace */

TEST_CASE("the fake CRC is the one of zlib")
{
    /* zlib.crc32(b"12345678") */
    FakeCrc::start();
    FakeCrc::add(0x34333231U);
    FakeCrc::add(0x38373635U);
    CHECK(FakeCrc::value() == 0x9AE0DAAFU);
}

TEST_CASE("valid images")
{
    for (const std::size_t size : {0x440U, 0x450U, 0x2000U, 0x40000U}) {
        FakeFlash::reset();
        install(makeImage(size));
        CHECK(isValid());
    }
}

TEST_CASE("images that are not valid")
{
    FakeFlash::reset();
    CHECK_FALSE(isValid());  /* erased flash */

    Image image = makeImage(0x1000U);
    SUBCASE("each changed byte of a few places")
    {
        for (const std::size_t at : {0U, 0x405U, 0x418U, 0x41CU, 0x7FFU, 0xFFFU}) {
            Image changed = image;
            changed[at] ^= 0x10U;
            install(changed);
            CHECK_FALSE(isValid());
        }
    }
    SUBCASE("longer than the space it has")
    {
        install(image);
        CHECK(isValid(0x1000U));
        CHECK_FALSE(isValid(0xFF0U));
    }
    SUBCASE("a stack outside the SRAM")
    {
        install(makeImage(0x1000U, "APP_Nexus_v1_01-02-03", 0x20044008U));
        CHECK_FALSE(isValid());
    }
    SUBCASE("a reset handler outside the image: linked for another region")
    {
        install(makeImage(0x1000U, "APP_Nexus_v1_01-02-03", 0x20001000U, 0x08000421U));
        CHECK_FALSE(isValid());
    }
    SUBCASE("a word torn by a power loss")
    {
        install(image);
        FakeFlash::tornWord = NEXUS_APP_FLASH_ORIGIN + 0x800U;
        CHECK_FALSE(isValid());
        FakeFlash::tornWord = 0U;
        CHECK(isValid());
    }
}

TEST_CASE("the version of an image")
{
    FakeFlash::reset();
    CHECK(image::readVersion<FakeFlash>(NEXUS_APP_FLASH_ORIGIN).size == 0U);

    install(makeImage(0x1000U, "APP_Nexus_v1_12-34-56"));
    const image::Version version = image::readVersion<FakeFlash>(NEXUS_APP_FLASH_ORIGIN);
    CHECK(std::string(version.text, version.text + version.size) == "APP_Nexus_v1_12-34-56");
    CHECK(image::versionNumber(version, NEXUS_RECORD_MAJOR_OFFSET) == 12U);
    CHECK(image::versionNumber(version, NEXUS_RECORD_MINOR_OFFSET) == 34U);
    CHECK(image::versionNumber(image::Version{}, NEXUS_RECORD_MAJOR_OFFSET) == 0U);

    install(makeImage(0x1000U, "APP_Nexus_v1_1x-34-56"));
    CHECK(image::readVersion<FakeFlash>(NEXUS_APP_FLASH_ORIGIN).size == 0U);
}

/* The application's tests check that it writes the same records (SW-22). */
TEST_CASE("the hand-off record")
{
    Image record(std::begin(nexus_reference_short), std::end(nexus_reference_short));
    const auto read = [](Image bytes, bool sealed) {
        if (sealed) {
            putWord(bytes, bytes.size() - 4U, crcOf(Image(bytes.begin(), bytes.end() - 4)));
        }
        std::uint32_t words[boot::handOffWords] = {};
        for (std::size_t i = 0U; i < bytes.size(); ++i) {
            words[i / 4U] |= static_cast<std::uint32_t>(bytes[i]) << (8U * (i % 4U));
        }
        return boot::readRequest<FakeCrc>(words);
    };

    const boot::Request request = read(record, false);
    CHECK(request.server == NEXUS_REFERENCE_SHORT_SERVER);
    CHECK(std::string(request.path, request.path + request.pathLength) == NEXUS_REFERENCE_SHORT_PATH);

    const boot::Request longest = read(Image(std::begin(nexus_reference_long), std::end(nexus_reference_long)), false);
    CHECK(longest.server == NEXUS_REFERENCE_LONG_SERVER);
    CHECK(std::string(longest.path, longest.path + longest.pathLength) == NEXUS_REFERENCE_LONG_PATH);

    Image damaged = record;
    damaged[8] ^= 1U;
    CHECK(read(damaged, false).pathLength == 0U);               /* the CRC does not match */
    CHECK(read(Image(record.size(), 0U), true).pathLength == 0U);  /* cleared */
    record[4] = 128U;
    CHECK(read(record, true).pathLength == 0U);                 /* not a node ID */
}
