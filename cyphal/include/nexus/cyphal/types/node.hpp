/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/types/node.hpp
 * @brief     uavcan.node.Heartbeat 1.0 and the response of uavcan.node.GetInfo 1.0.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, sections 6.4.4 and 6.4.2. The request of GetInfo is empty.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_NODE_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_NODE_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"

namespace nexus::cyphal::node {

enum class Health : std::uint8_t { nominal = 0U, advisory = 1U, caution = 2U, warning = 3U };
enum class Mode : std::uint8_t { operational = 0U, initialization = 1U, maintenance = 2U, softwareUpdate = 3U };

struct Heartbeat {
    std::uint32_t uptimeS = 0U;
    Health health = Health::nominal;
    Mode mode = Mode::operational;
    std::uint8_t statusCode = 0U;
};

inline constexpr std::size_t heartbeatSize = 7U;

constexpr Writer<heartbeatSize> serialize(const Heartbeat& heartbeat) noexcept
{
    Writer<heartbeatSize> out;
    out.integer(heartbeat.uptimeS, 4U);
    out.byte(static_cast<std::uint8_t>(heartbeat.health));
    out.byte(static_cast<std::uint8_t>(heartbeat.mode));
    out.byte(heartbeat.statusCode);
    return out;
}

struct Version {
    std::uint8_t major = 0U;
    std::uint8_t minor = 0U;
};

inline constexpr std::size_t uniqueIdSize = 16U;
inline constexpr std::size_t nameCapacity = 50U;

struct Info {
    Version protocol{1U, 0U};
    Version hardware = {};
    Version software = {};
    std::uint8_t uniqueId[uniqueIdSize] = {};
    Bytes name = {};  /* 1 to nameCapacity characters */
};

/* The 30 bytes of fixed fields, the name with its length, and the two empty arrays that end it. */
inline constexpr std::size_t infoCapacity = 30U + 1U + nameCapacity + 2U;

constexpr Writer<infoCapacity> serialize(const Info& info) noexcept
{
    Writer<infoCapacity> out;
    const Version versions[] = {info.protocol, info.hardware, info.software};
    for (const Version& version : versions) {
        out.byte(version.major);
        out.byte(version.minor);
    }
    out.integer(0U, 8U);  /* software_vcs_revision_id, not used */
    out.bytes(Bytes{info.uniqueId, uniqueIdSize});
    const std::size_t length = (info.name.size < nameCapacity) ? info.name.size : nameCapacity;
    out.byte(static_cast<std::uint8_t>(length));
    out.bytes(Bytes{info.name.data, length});
    out.byte(0U);  /* software_image_crc, none */
    out.byte(0U);  /* certificate_of_authenticity, none */
    return out;
}

}  /* namespace nexus::cyphal::node */

#endif
