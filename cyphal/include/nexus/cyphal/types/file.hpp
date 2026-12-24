/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/types/file.hpp
 * @brief     uavcan.file.GetInfo 0.2 and uavcan.file.Read 1.1: the requests written, the responses read.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, sections 6.2.1.1 and 6.2.4.1, with Path 2.0 and Error 1.0.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_FILE_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TYPES_FILE_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/serialization.hpp"

namespace nexus::cyphal::file {

inline constexpr std::size_t pathCapacity = 255U;
/* A block shorter than this is the end of the file. */
inline constexpr std::size_t blockSize = 256U;

inline constexpr std::uint16_t errorOk = 0U;

inline constexpr std::size_t infoRequestCapacity = 1U + pathCapacity;

constexpr Writer<infoRequestCapacity> serializeInfoRequest(const Bytes& path) noexcept
{
    Writer<infoRequestCapacity> out;
    out.byte(static_cast<std::uint8_t>(path.size));
    out.bytes(path);
    return out;
}

struct InfoResponse {
    std::uint16_t error = 0U;
    std::uint64_t size = 0U;
    bool isFile = false;
    bool isReadable = false;
};

constexpr InfoResponse deserializeInfoResponse(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    InfoResponse response;
    response.error = static_cast<std::uint16_t>(in.integer(2U));
    response.size = in.integer(5U);
    static_cast<void>(in.integer(5U));  /* the time of the last modification */
    const std::uint64_t flags = in.integer(1U);
    response.isFile = (flags & 1U) != 0U;
    response.isReadable = (flags & 4U) != 0U;
    return response;
}

inline constexpr std::size_t readRequestCapacity = 5U + 1U + pathCapacity;

constexpr Writer<readRequestCapacity> serializeReadRequest(std::uint32_t offset, const Bytes& path) noexcept
{
    Writer<readRequestCapacity> out;
    out.integer(offset, 5U);
    out.byte(static_cast<std::uint8_t>(path.size));
    out.bytes(path);
    return out;
}

struct ReadResponse {
    std::uint16_t error = 0U;
    Bytes data = {};       /* in the buffer it was read from */
    bool wellFormed = false;  /* the data is as long as its length field says, and fits a block */
};

/* The serialized size of a full block. */
inline constexpr std::size_t readResponseCapacity = 2U + 2U + blockSize;

constexpr ReadResponse deserializeReadResponse(const Bytes& payload) noexcept
{
    Reader in(payload.data, payload.size);
    ReadResponse response;
    response.error = static_cast<std::uint16_t>(in.integer(2U));
    const std::size_t length = static_cast<std::size_t>(in.integer(2U));
    response.data = in.bytes(length);
    response.wellFormed = (length <= blockSize) && (response.data.size == length);
    return response;
}

}  /* namespace nexus::cyphal::file */

#endif
