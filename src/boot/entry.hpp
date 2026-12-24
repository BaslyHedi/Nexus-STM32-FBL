/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/boot/entry.hpp
 * @brief     The decision at power-up: update, start the application, or stay in the FBL.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-10, SW-18
 *
 * The order is the rule: a request that the application handed over comes first, then a valid
 * application, and without either the FBL stays and waits for a request on the bus.
 *
 * A forced stay, wanted later, is one more input here, tested before applicationValid.
 */

#ifndef NEXUS_SRC_BOOT_ENTRY_HPP
#define NEXUS_SRC_BOOT_ENTRY_HPP

#include <cstdint>

namespace nexus::fbl::boot {

enum class Entry : std::uint8_t { update, application, stay };

constexpr Entry decide(bool requestHandedOver, bool applicationValid) noexcept
{
    Entry entry = Entry::stay;
    if (requestHandedOver) {
        entry = Entry::update;
    } else if (applicationValid) {
        entry = Entry::application;
    } else {
        /* Nothing to start: stay. */
    }
    return entry;
}

static_assert(decide(true, true) == Entry::update, "entry: a request comes before the application");
static_assert(decide(true, false) == Entry::update, "entry: a request needs no application");
static_assert(decide(false, true) == Entry::application, "entry: a valid application is started");
static_assert(decide(false, false) == Entry::stay, "entry: without an application the FBL stays");

}  /* namespace nexus::fbl::boot */

#endif
