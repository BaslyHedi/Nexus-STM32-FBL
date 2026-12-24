/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/boot/hand_off.hpp
 * @brief     Checks the hand-off record the application left.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-10, SW-18
 *
 * After a power-on the backup SRAM holds noise. The magic, the CRC and the ranges of the fields
 * separate a request from it.
 */

#ifndef NEXUS_SRC_BOOT_HAND_OFF_HPP
#define NEXUS_SRC_BOOT_HAND_OFF_HPP

#include <cstddef>
#include <cstdint>

#include "nexus_stm32/hand_off.h"
#include "nexus_stm32/memory_map.h"
#include "port/port.hpp"

namespace nexus::fbl::boot {

/* The record is read as words: the backup SRAM has its ECC on 32 bits. */
inline constexpr std::size_t handOffWords = sizeof(nexus_hand_off_t) / sizeof(std::uint32_t);

/* What the record asks for. A path of size 0: nothing. */
struct Request {
    std::uint8_t server = 0U;
    std::uint8_t path[NEXUS_HANDOFF_PATH_CAPACITY] = {};
    std::size_t pathLength = 0U;
};

namespace detail {
constexpr std::uint8_t byteAt(const std::uint32_t (&words)[handOffWords], std::size_t offset) noexcept
{
    return static_cast<std::uint8_t>((words[offset / 4U] >> (8U * (offset % 4U))) & 0xFFU);
}
}  /* namespace detail */

static_assert(sizeof(nexus_hand_off_t) == 268U, "hand-off: no padding, 268 bytes");
static_assert(sizeof(nexus_hand_off_t) <= NEXUS_HANDOFF_LENGTH, "hand-off: the record fits its region");
static_assert(offsetof(nexus_hand_off_t, magic) == 0U, "hand-off: the magic is the first word");
static_assert(offsetof(nexus_hand_off_t, crc) == ((handOffWords - 1U) * 4U), "hand-off: the CRC is the last word");

template <class Crc>
Request readRequest(const std::uint32_t (&words)[handOffWords]) noexcept
{
    static_assert(port::isCrc<Crc>, "readRequest: Crc does not meet src/port/port.hpp");
    constexpr std::uint8_t largestNodeId = 127U;

    Crc::start();
    for (std::size_t index = 0U; index < (handOffWords - 1U); ++index) {
        Crc::add(words[index]);
    }
    const std::uint8_t server = detail::byteAt(words, offsetof(nexus_hand_off_t, server_node_id));

    Request request;
    if ((words[0] == NEXUS_HANDOFF_MAGIC) && (words[handOffWords - 1U] == Crc::value()) &&
        (server <= largestNodeId)) {
        request.server = server;
        request.pathLength = detail::byteAt(words, offsetof(nexus_hand_off_t, path_length));
        for (std::size_t index = 0U; index < request.pathLength; ++index) {
            request.path[index] = detail::byteAt(words, offsetof(nexus_hand_off_t, path) + index);
        }
    }
    return request;
}

}  /* namespace nexus::fbl::boot */

#endif
