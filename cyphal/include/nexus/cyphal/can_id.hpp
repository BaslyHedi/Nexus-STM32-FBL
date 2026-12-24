/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/can_id.hpp
 * @brief     The 29-bit CAN identifier of a Cyphal frame, encoded and decoded.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, section 4.2.1, figure 4.3. A message carries no destination. An
 * anonymous message is refused: the FBL subscribes to none.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_CAN_ID_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_CAN_ID_HPP

#include <cstdint>

namespace nexus::cyphal {

inline constexpr std::uint8_t nodeIdMax = 127U;

enum class Kind : std::uint8_t { message, request, response };

struct CanId {
    Kind kind = Kind::message;
    std::uint8_t priority = 0U;
    std::uint16_t port = 0U;        /* the subject-ID or the service-ID */
    std::uint8_t destination = 0U;  /* services only */
    std::uint8_t source = 0U;
};

namespace detail {
inline constexpr std::uint32_t serviceBit = 1UL << 25U;
inline constexpr std::uint32_t anonymousBit = 1UL << 24U;  /* messages */
inline constexpr std::uint32_t requestBit = 1UL << 24U;    /* services */
inline constexpr std::uint32_t reserved23 = 1UL << 23U;
inline constexpr std::uint32_t reserved7 = 1UL << 7U;      /* messages */
/* Bits 22 and 21 of a message: sent as 1, ignored when received. */
inline constexpr std::uint32_t messageOnes = 3UL << 21U;
inline constexpr std::uint32_t priorityPos = 26U;
inline constexpr std::uint32_t servicePos = 14U;
inline constexpr std::uint32_t subjectPos = 8U;
inline constexpr std::uint32_t destinationPos = 7U;
inline constexpr std::uint32_t nodeMask = 0x7FU;
inline constexpr std::uint32_t serviceMask = 0x1FFU;
inline constexpr std::uint32_t subjectMask = 0x1FFFU;
}  /* namespace detail */

constexpr std::uint32_t encodeId(const CanId& id) noexcept
{
    std::uint32_t raw = (static_cast<std::uint32_t>(id.priority & 7U) << detail::priorityPos) |
                        (id.source & detail::nodeMask);
    if (id.kind == Kind::message) {
        raw |= detail::messageOnes | ((id.port & detail::subjectMask) << detail::subjectPos);
    } else {
        raw |= detail::serviceBit | ((id.port & detail::serviceMask) << detail::servicePos) |
               ((id.destination & detail::nodeMask) << detail::destinationPos);
        if (id.kind == Kind::request) {
            raw |= detail::requestBit;
        }
    }
    return raw;
}

/* False for an identifier that is not one of a Cyphal v1.0 frame, or anonymous. */
constexpr bool decodeId(std::uint32_t raw, CanId& id) noexcept
{
    bool valid = (raw & detail::reserved23) == 0U;
    id.priority = static_cast<std::uint8_t>((raw >> detail::priorityPos) & 7U);
    id.source = static_cast<std::uint8_t>(raw & detail::nodeMask);
    if ((raw & detail::serviceBit) != 0U) {
        id.kind = ((raw & detail::requestBit) != 0U) ? Kind::request : Kind::response;
        id.port = static_cast<std::uint16_t>((raw >> detail::servicePos) & detail::serviceMask);
        id.destination = static_cast<std::uint8_t>((raw >> detail::destinationPos) & detail::nodeMask);
    } else {
        id.kind = Kind::message;
        id.port = static_cast<std::uint16_t>((raw >> detail::subjectPos) & detail::subjectMask);
        id.destination = 0U;
        valid = valid && ((raw & (detail::anonymousBit | detail::reserved7)) == 0U);
    }
    return valid;
}

/* An acceptance filter: a frame passes when its identifier equals id in each bit set in mask. */
struct Filter {
    std::uint32_t id;
    std::uint32_t mask;
};

/* Lets through each service transfer addressed to a node, and nothing else. */
constexpr Filter serviceFilter(std::uint8_t nodeId) noexcept
{
    return Filter{detail::serviceBit | ((nodeId & detail::nodeMask) << detail::destinationPos),
                  detail::serviceBit | detail::reserved23 | (detail::nodeMask << detail::destinationPos)};
}

}  /* namespace nexus::cyphal */

#endif
