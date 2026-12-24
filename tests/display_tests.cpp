/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      tests/display_tests.cpp
 * @brief     Host tests of what the LED stick shows in each state.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-21
 */

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "leds/display.hpp"

using namespace nexus::fbl::leds;

namespace {

struct FakeLd2 {
    static void write(std::uint32_t) {}
};

struct FakeStick {
    static inline std::vector<std::uint8_t> shown;
    static void write(const std::uint8_t* bytes, std::size_t size) { shown.assign(bytes, bytes + size); }

    static std::size_t litLeds()
    {
        std::size_t lit = 0U;
        for (std::size_t at = 0U; at < shown.size(); at += 3U) {
            lit += ((shown[at] | shown[at + 1U] | shown[at + 2U]) != 0U) ? 1U : 0U;
        }
        return lit;
    }
};

/* The most LEDs lit at once over two sweeps of the pattern. */
std::size_t mostLit(Display<FakeLd2, FakeStick>& display, const Look& look, std::uint32_t& nowMs,
                    std::uint32_t received, std::uint32_t size)
{
    std::size_t most = 0U;
    for (int i = 0; i < 5000; ++i) {
        display.show(look, nowMs);
        display.update(nowMs, received, size);
        const std::size_t lit = FakeStick::litLeds();
        most = (lit > most) ? lit : most;
        ++nowMs;
    }
    return most;
}

}  /* namespace */

TEST_CASE("the idle pattern lights one LED at a time, also after a download that failed")
{
    Display<FakeLd2, FakeStick> display;
    std::uint32_t nowMs = 0U;
    CHECK(mostLit(display, idleLook, nowMs, 0U, 0U) == 1U);
    CHECK(mostLit(display, receivingLook, nowMs, 0U, 0U) == 3U);        /* the comet alone */
    CHECK(mostLit(display, receivingLook, nowMs, 4096U, 4096U) == 8U);  /* over a full fill */
    CHECK(mostLit(display, idleLook, nowMs, 4096U, 4096U) == 1U);
    CHECK(mostLit(display, idleLook, nowMs, 1024U, 4096U) == 1U);

    display.blank();
    CHECK(FakeStick::litLeds() == 0U);
}
