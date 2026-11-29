/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/leds/render.hpp
 * @brief     The colours of the LED stick, and a frame turned into the bytes of the stick.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-03
 *
 * Defined in docs/led-patterns.md, "Frames and levels" and "The stick on the wire". The bytes are
 * in the order of the wire, green, red, blue, LED 1 first; the colours are written in R, G, B.
 * main.cpp includes it, so the checks run on every build.
 */

#ifndef NEXUS_SRC_LEDS_RENDER_HPP
#define NEXUS_SRC_LEDS_RENDER_HPP

#include <cstddef>
#include <cstdint>

#include "leds/patterns.hpp"

namespace nexus::fbl::leds {

/* A colour at level 15. */
struct Colour {
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
};

/* The colours of the patterns, about a sixth of the LED's range (docs/led-patterns.md). */
namespace colours {
inline constexpr Colour blue{0U, 0U, 40U};
inline constexpr Colour amber{40U, 15U, 0U};
inline constexpr Colour magenta{40U, 0U, 30U};
inline constexpr Colour green{0U, 40U, 0U};
inline constexpr Colour cyan{0U, 30U, 40U};
/* The background of a look that has none: a LED at level 0 is dark. */
inline constexpr Colour off{0U, 0U, 0U};
}  /* namespace colours */

/* The bytes of one frame of the stick, as they go on the wire. */
inline constexpr std::size_t bytesPerLed = 3U;
inline constexpr std::size_t stickBytes = ledCount * bytesPerLed;

struct StickBytes {
    std::uint8_t bytes[stickBytes];
};

/* The level at which a LED shows its colour as written, and half of it, rounded up. */
inline constexpr std::uint32_t fullLevel = levelMask;
inline constexpr std::uint32_t halfLevel = 8U;

/*
 * One channel of a colour at a level: channel * ledLevel / 15, rounded down. Multiplied first: the
 * other order, channel / 15 * ledLevel, would turn every channel below 15 into 0. A level above 15
 * cannot come out of a frame; it is held at 15, so the result always fits a byte.
 */
constexpr std::uint8_t scale(std::uint8_t channel, std::uint32_t ledLevel) noexcept
{
    std::uint32_t held = ledLevel;
    if (held > fullLevel) {
        held = fullLevel;
    }
    /* At most 255 * 15 / 15 = 255: the cast back to a byte loses nothing. */
    return static_cast<std::uint8_t>((static_cast<std::uint32_t>(channel) * held) / fullLevel);
}

/* A colour at a level, the three channels scaled alike. */
constexpr Colour atLevel(Colour colour, std::uint32_t ledLevel) noexcept
{
    return Colour{scale(colour.red, ledLevel), scale(colour.green, ledLevel),
                  scale(colour.blue, ledLevel)};
}

/*
 * A frame in a colour over a background: three bytes per LED, green, red, blue, LED 1 first. A LED
 * above level 0 shows the colour at its level, a LED at level 0 shows the background as given.
 */
constexpr StickBytes render(std::uint32_t frame, Colour colour, Colour background) noexcept
{
    /* Zeroed here: a constexpr function of C++17 may not leave a variable uninitialized. */
    StickBytes out{};
    for (std::uint32_t led = 0U; led < ledCount; ++led) {
        const std::uint32_t ledLevel = level(frame, led);
        Colour shown = background;
        if (ledLevel > 0U) {
            shown = atLevel(colour, ledLevel);
        }
        const std::size_t first = static_cast<std::size_t>(led) * bytesPerLed;
        out.bytes[first] = shown.green;
        out.bytes[first + 1U] = shown.red;
        out.bytes[first + 2U] = shown.blue;
    }
    return out;
}

/* A frame in a colour, the LEDs at level 0 dark. */
constexpr StickBytes render(std::uint32_t frame, Colour colour) noexcept
{
    return render(frame, colour, colours::off);
}

/* The checks of exercise 2. */
static_assert(scale(40U, 15U) == 40U, "scale: level 15 is the colour");
static_assert(scale(40U, 6U) == 16U, "scale: amber red at level 6");
static_assert(scale(15U, 6U) == 6U, "scale: amber green at level 6");
static_assert(scale(40U, 0U) == 0U, "scale: level 0 is off");

static_assert(render(0x0000000FU, colours::amber).bytes[0] == 15U, "render: green first");
static_assert(render(0x0000000FU, colours::amber).bytes[1] == 40U, "render: then red");
static_assert(render(0x0000000FU, colours::amber).bytes[2] == 0U, "render: then blue");
static_assert(render(0x60000000U, colours::amber).bytes[21] == 6U, "render: LED 8 last, its green");
static_assert(render(0x60000000U, colours::amber).bytes[22] == 16U, "render: LED 8 last, its red");
static_assert(render(0x00000000U, colours::magenta).bytes[0] == 0U, "render: frame 0, first byte");
static_assert(render(0x00000000U, colours::magenta).bytes[stickBytes - 1U] == 0U, "render: frame 0, last byte");

/* The two colours of the FBL-Updater, both at half. */
static_assert(atLevel(colours::magenta, halfLevel).red == 21U, "atLevel: magenta red at half");
static_assert(atLevel(colours::magenta, halfLevel).blue == 16U, "atLevel: magenta blue at half");
static_assert(render(0x08080808U, colours::cyan, atLevel(colours::magenta, halfLevel)).bytes[0] == 16U,
              "render: LED 1 at level 8 is cyan, its green");
static_assert(render(0x08080808U, colours::cyan, atLevel(colours::magenta, halfLevel)).bytes[2] == 21U,
              "render: LED 1 at level 8 is cyan, its blue");
static_assert(render(0x08080808U, colours::cyan, atLevel(colours::magenta, halfLevel)).bytes[4] == 21U,
              "render: LED 2 at level 0 is the background, magenta red");
static_assert(render(0x08080808U, colours::cyan, atLevel(colours::magenta, halfLevel)).bytes[5] == 16U,
              "render: LED 2 at level 0 is the background, magenta blue");

}  /* namespace nexus::fbl::leds */

#endif
