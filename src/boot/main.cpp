/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/boot/main.cpp
 * @brief     Entry point of the bootloader.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22
 *
 * Temporary, until the update state machine exists: a demo of the three FBL looks (T1.3) in a
 * loop. Idle for one sweep of the stick, receiving for 5 s over a download faked from the time,
 * the FBL-Updater for 3 s, then idle again. Two players start on the same tick at each stage, one
 * for LD2 and one for the stick, and each output is written when what it shows changes.
 */

#include <cstddef>
#include <cstdint>

#include "stm32h533/leds/leds.hpp"
#include "stm32h533/stick/stick.hpp"
#include "stm32h533/stick/ws2812.hpp"
#include "stm32h533/tick/tick.hpp"
#include "leds/compose.hpp"
#include "leds/looks.hpp"
#include "leds/player.hpp"
#include "leds/render.hpp"

/* The stick's frame on the wire, the time Stick::write blocks for. Pinned on purpose: a change of it
 * is a change of what the CAN receive FIFO has to cover while the stick is written. */
static_assert(nexus::fbl::stm32h533::ws2812::bytesNs(nexus::fbl::leds::stickBytes) == 240000U,
              "main: a frame of the stick takes 240 us");

/* With -ffreestanding main is not special to the compiler, so -Wmissing-declarations wants this. */
int main();

namespace {

using nexus::fbl::leds::Look;

/* One stage of the demo: a look, how long it is shown, and whether a download fill runs under it. */
struct Stage {
    const Look& look;
    std::uint32_t durationMs;
    bool showsProgress;
};

/* Idle for one sweep: the burst on each of the eight LEDs in turn. */
constexpr std::uint32_t idleSweepMs =
    nexus::fbl::leds::ledCount * nexus::fbl::leds::passDurationMs(nexus::fbl::leds::idleStick);
static_assert(idleSweepMs == 2400U, "demo: one idle sweep takes 2.4 s");

constexpr std::uint32_t receivingMs = 5000U;
/* The faked download ends 500 ms before the stage, so the full fill is seen for a moment. */
constexpr std::uint32_t downloadMs = receivingMs - 500U;

constexpr Stage stages[] = {
    {nexus::fbl::leds::idleLook, idleSweepMs, false},
    {nexus::fbl::leds::receivingLook, receivingMs, true},
    {nexus::fbl::leds::updaterLook, 3000U, false},
};
constexpr std::size_t stageCount = sizeof(stages) / sizeof(stages[0]);

/* The stick's frame: the pattern's, and under it the fill of a download faked from the time spent
 * in the stage, as if one byte arrived per millisecond of a download of downloadMs bytes. */
std::uint32_t stickFrame(const Stage& stage, std::uint32_t patternFrame, std::uint32_t elapsedMs)
{
    std::uint32_t frame = patternFrame;
    if (stage.showsProgress) {
        const std::uint32_t steps = nexus::fbl::leds::fill(elapsedMs, downloadMs);
        frame = nexus::fbl::leds::combine(patternFrame, nexus::fbl::leds::fillFrame(steps));
    }
    return frame;
}

/* The stick's frame in the look's colours, on the wire. */
void writeStick(std::uint32_t frame, const Look& look)
{
    const nexus::fbl::leds::StickBytes out =
        nexus::fbl::leds::render(frame, look.colour, look.background);
    nexus::fbl::stm32h533::Stick::write(out.bytes, nexus::fbl::leds::stickBytes);
}

}  /* namespace */

int main()
{
    using nexus::fbl::leds::Player;
    using nexus::fbl::stm32h533::Leds;
    using nexus::fbl::stm32h533::Stick;
    using nexus::fbl::stm32h533::Tick;

    /* Reset clock: HSI, 32 MHz (HSIDIV = 2, RM0481 section 11.4.2), until the clock driver exists. */
    constexpr std::uint32_t coreClockHz = 32000000U;

    Leds::init();
    Stick::init();
    Tick::init(coreClockHz);

    Player ld2;
    Player stick;
    std::size_t current = 0U;
    std::uint32_t stageStartMs = Tick::now();
    /* True when a stage starts, the first one included: both outputs are then written as they are. */
    bool starting = true;
    std::uint32_t shownFrame = 0U;

    for (;;) {
        const std::uint32_t nowMs = Tick::now();

        if ((nowMs - stageStartMs) >= stages[current].durationMs) {
            current = (current + 1U) % stageCount;
            stageStartMs = nowMs;
            starting = true;
        }
        const Stage& stage = stages[current];

        if (starting) {
            ld2.start(stage.look.ld2, stageStartMs);
            stick.start(stage.look.stick, stageStartMs);
        }

        if (ld2.update(nowMs) || starting) {
            Leds::write(ld2.frame());
        }

        /* The frame depends on nowMs alone, so it changes at most once per millisecond: the stick
         * gets the low of 300 us it latches on between two writes. */
        static_cast<void>(stick.update(nowMs));
        const std::uint32_t frame = stickFrame(stage, stick.frame(), nowMs - stageStartMs);
        if ((frame != shownFrame) || starting) {
            writeStick(frame, stage.look);
            shownFrame = frame;
        }

        starting = false;
    }
}
