/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/frame.hpp
 * @brief     A classic CAN frame with a 29-bit identifier, and the tail byte Cyphal puts in it.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, section 4.2.2: the last byte of the data field is the tail byte, the
 * bytes before it are payload.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_FRAME_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_FRAME_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::cyphal {

/* The data field of classic CAN, and what is left of it for the payload. */
inline constexpr std::size_t frameCapacity = 8U;
inline constexpr std::size_t framePayload = frameCapacity - 1U;

struct Frame {
    std::uint32_t id = 0U;
    std::uint8_t size = 0U;
    std::uint8_t data[frameCapacity] = {};
};

/* The transfer-ID counts modulo 32. */
inline constexpr std::uint8_t transferIdMask = 0x1FU;

struct Tail {
    bool start;
    bool end;
    bool toggle;
    std::uint8_t transferId;
};

constexpr std::uint8_t encodeTail(Tail tail) noexcept
{
    return static_cast<std::uint8_t>((tail.start ? 0x80U : 0U) | (tail.end ? 0x40U : 0U) |
                                     (tail.toggle ? 0x20U : 0U) | (tail.transferId & transferIdMask));
}

constexpr Tail decodeTail(std::uint8_t byte) noexcept
{
    return Tail{(byte & 0x80U) != 0U, (byte & 0x40U) != 0U, (byte & 0x20U) != 0U,
                static_cast<std::uint8_t>(byte & transferIdMask)};
}

}  /* namespace nexus::cyphal */

#endif
