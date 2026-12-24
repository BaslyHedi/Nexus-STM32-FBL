/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/types/registers.hpp
 * @brief     uavcan.register.Access 1.0 and uavcan.register.List 1.0, for read-only string registers.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03, SW-13
 *
 * Cyphal Specification v1.0, sections 6.8.1 to 6.8.4. The value of a request is not read: each
 * register here is immutable, and a write to one has no effect. No timestamp: it is sent as 0.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_REGISTERS_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_REGISTERS_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"

namespace nexus::cyphal::registers {

/* The longest name and the longest string the registers here may have. The types allow 255 and 256. */
inline constexpr std::size_t nameCapacity = 64U;
inline constexpr std::size_t textCapacity = 64U;

/* The name asked for, in the buffer it was read from. */
constexpr Bytes deserializeAccessRequest(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    const std::size_t length = static_cast<std::size_t>(in.integer(1U));
    return in.bytes(length);
}

/* The tags of the union uavcan.register.Value. */
inline constexpr std::uint8_t tagEmpty = 0U;
inline constexpr std::uint8_t tagString = 1U;
/* Bit 0 is mutable, bit 1 is persistent. */
inline constexpr std::uint8_t flagsImmutablePersistent = 2U;

inline constexpr std::size_t timestampSize = 7U;
inline constexpr std::size_t accessResponseCapacity = timestampSize + 1U + 1U + 2U + textCapacity;

/* A register that exists. A text of length 0 is a value, not the empty value. */
constexpr Writer<accessResponseCapacity> serializeText(const Bytes& text) noexcept
{
    Writer<accessResponseCapacity> out;
    const std::size_t length = (text.size < textCapacity) ? text.size : textCapacity;
    out.integer(0U, timestampSize);
    out.byte(flagsImmutablePersistent);
    out.byte(tagString);
    out.integer(length, 2U);
    out.bytes(Bytes{text.data, length});
    return out;
}

/* A register that does not exist: the empty value. */
constexpr Writer<accessResponseCapacity> serializeMissing() noexcept
{
    Writer<accessResponseCapacity> out;
    out.integer(0U, timestampSize);
    out.byte(0U);
    out.byte(tagEmpty);
    return out;
}

constexpr std::uint16_t deserializeListRequest(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    return static_cast<std::uint16_t>(in.integer(2U));
}

/* An empty name says that the index is past the last register. */
constexpr Writer<1U + nameCapacity> serializeListResponse(const Bytes& name) noexcept
{
    Writer<1U + nameCapacity> out;
    const std::size_t length = (name.size < nameCapacity) ? name.size : nameCapacity;
    out.byte(static_cast<std::uint8_t>(length));
    out.bytes(Bytes{name.data, length});
    return out;
}

}  /* namespace nexus::cyphal::registers */

#endif
