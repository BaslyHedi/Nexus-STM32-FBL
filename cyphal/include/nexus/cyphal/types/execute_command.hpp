/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/types/execute_command.hpp
 * @brief     uavcan.node.ExecuteCommand 1.3: the request read, the response written.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, section 6.4.1.1. The optional output of the response stays empty.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_EXECUTE_COMMAND_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_EXECUTE_COMMAND_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"

namespace nexus::cyphal::command {

inline constexpr std::uint16_t beginSoftwareUpdate = 65533U;

enum class Status : std::uint8_t {
    success = 0U,
    failure = 1U,
    notAuthorized = 2U,
    badCommand = 3U,
    badParameter = 4U,
    badState = 5U,
    internalError = 6U
};

struct Request {
    std::uint16_t command = 0U;
    Bytes parameter = {};  /* in the buffer it was read from */
};

constexpr Request deserialize(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    Request request;
    request.command = static_cast<std::uint16_t>(in.integer(2U));
    const std::size_t length = static_cast<std::size_t>(in.integer(1U));
    request.parameter = in.bytes(length);
    return request;
}

inline constexpr std::size_t responseSize = 2U;

constexpr Writer<responseSize> serialize(Status status) noexcept
{
    Writer<responseSize> out;
    out.byte(static_cast<std::uint8_t>(status));
    out.byte(0U);  /* the length of the output */
    return out;
}

}  /* namespace nexus::cyphal::command */

#endif
