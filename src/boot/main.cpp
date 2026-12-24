/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/boot/main.cpp
 * @brief     Entry point of the bootloader: decides what to start, then wires the parts together.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-10, SW-14, SW-17, SW-18, SW-19
 *
 * Nothing but the CRC unit and the backup SRAM is used before the decision, and both are put back,
 * so an application starts on a device that is as it is after a reset (SW-18).
 *
 * The loop is one pass of the node and one of the LEDs. No pass waits longer than a write of the
 * LED stick, which the receive FIFO of the CAN covers (drivers/stm32h533/fdcan/fdcan.hpp).
 */

#include <cstddef>
#include <cstdint>

#include "boot/entry.hpp"
#include "boot/hand_off.hpp"
#include "image/image.hpp"
#include "leds/display.hpp"
#include "leds/looks.hpp"
#include "nexus/cyphal/can_id.hpp"
#include "nexus_stm32/memory_map.h"
#include "node/node.hpp"
#include "stm32h533/backup/backup.hpp"
#include "stm32h533/clock/clock.hpp"
#include "stm32h533/crc/crc.hpp"
#include "stm32h533/fdcan/fdcan.hpp"
#include "stm32h533/flash/flash.hpp"
#include "stm32h533/leds/leds.hpp"
#include "stm32h533/stick/stick.hpp"
#include "stm32h533/stick/ws2812.hpp"
#include "stm32h533/system/system.hpp"
#include "stm32h533/tick/tick.hpp"
#include "update/update.hpp"

/* The stick's frame on the wire, the time Stick::write blocks for. Pinned on purpose: a change of it
 * is a change of what the CAN receive FIFO has to cover while the stick is written. */
static_assert(nexus::fbl::stm32h533::ws2812::bytesNs(nexus::fbl::leds::stickBytes) == 240000U,
              "main: a frame of the stick takes 240 us");

/* fill() multiplies the bytes received by the steps of the fill, in 32 bits (leds/compose.hpp). */
static_assert(NEXUS_APP_FLASH_LENGTH <= (0xFFFFFFFFU / nexus::fbl::leds::fillSteps),
              "main: the progress of the largest image does not overflow");

/* With -ffreestanding main is not special to the compiler, so -Wmissing-declarations wants this. */
int main();

namespace {

namespace board = nexus::fbl::stm32h533;

using ApplicationCheck = nexus::fbl::image::Check<board::Flash, board::Crc>;
using Updater = nexus::fbl::update::Update<board::Flash, board::Crc>;
using Node = nexus::fbl::node::Node<board::Fdcan, Updater>;
using Display = nexus::fbl::leds::Display<board::Leds, board::Stick>;

bool applicationValid()
{
    ApplicationCheck check;
    check.start(NEXUS_APP_FLASH_ORIGIN, NEXUS_APP_FLASH_LENGTH);
    while (check.step()) {
    }
    return check.valid();
}

nexus::fbl::boot::Request handedOverRequest()
{
    std::uint32_t words[nexus::fbl::boot::handOffWords];
    board::Backup::take(words, nexus::fbl::boot::handOffWords);
    return nexus::fbl::boot::readRequest<board::Crc>(words);
}

nexus::fbl::node::Identity identity(bool withApplication)
{
    nexus::fbl::node::Identity identity;
    board::System::uniqueId(identity.uniqueId);
    identity.bootloader = nexus::fbl::image::readVersion<board::Flash>(NEXUS_FBL_FLASH_ORIGIN);
    if (withApplication) {
        identity.application = nexus::fbl::image::readVersion<board::Flash>(NEXUS_APP_FLASH_ORIGIN);
    }
    return identity;
}

/* The FBL itself: until an update succeeds, and then a reset into the new application. */
[[noreturn]] void run(const nexus::fbl::boot::Request& request, bool withApplication)
{
    board::Clock::startCrystal();
    board::Leds::init();
    board::Stick::init();
    board::Tick::init(board::Clock::coreHz);

    const nexus::fbl::node::Identity self = identity(withApplication);
    Updater updater;
    Node node(updater, self);
    Display display;

    if (request.pathLength != 0U) {
        node.beginUpdate(request.server, nexus::cyphal::Bytes{request.path, request.pathLength});
    }

    bool onBus = false;
    while (!(updater.done() && node.drained() && board::Fdcan::idle())) {
        const std::uint32_t nowMs = board::Tick::now();
        if (onBus) {
            node.poll(nowMs);
        } else if (board::Clock::crystalReady()) {
            constexpr nexus::cyphal::Filter filter = nexus::cyphal::serviceFilter(nexus::fbl::node::nodeId);
            board::Fdcan::init(filter.id, filter.mask);
            onBus = true;
        } else {
            /* The crystal is starting. */
        }

        display.show((updater.running() || updater.done()) ? nexus::fbl::leds::receivingLook
                                                         : nexus::fbl::leds::idleLook,
                     nowMs);
        display.update(nowMs, updater.received(), updater.size());
    }

    display.blank();
    board::System::reset();
}

}  /* namespace */

int main()
{
    using nexus::fbl::boot::Entry;

    const nexus::fbl::boot::Request request = handedOverRequest();
    const bool valid = applicationValid();
    board::Crc::stop();

    if (nexus::fbl::boot::decide(request.pathLength != 0U, valid) == Entry::application) {
        board::System::jump(NEXUS_APP_FLASH_ORIGIN);
    }
    run(request, valid);
}
