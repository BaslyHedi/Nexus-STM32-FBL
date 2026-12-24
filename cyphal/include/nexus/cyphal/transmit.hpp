/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/transmit.hpp
 * @brief     Splits a transfer into frames and holds them until the CAN controller takes them.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, section 4.2.2. A payload of up to 7 bytes is one frame. A longer one
 * is followed by its CRC, high byte first, and each frame but the last is full.
 *
 * A transfer goes into the queue whole or not at all: half a transfer is of no use to a receiver.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TRANSMIT_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_TRANSMIT_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/can_id.hpp"
#include "nexus/cyphal/frame.hpp"
#include "nexus/cyphal/transfer_crc.hpp"

namespace nexus::cyphal {

inline constexpr std::size_t transferCrcSize = 2U;

/* The number of frames a payload takes. */
constexpr std::size_t framesFor(std::size_t payloadSize) noexcept
{
    std::size_t frames = 1U;
    if (payloadSize > framePayload) {
        frames = (payloadSize + transferCrcSize + framePayload - 1U) / framePayload;
    }
    return frames;
}

template <std::size_t Capacity>
class TransmitQueue {
public:
    /* Queues a transfer. False when it does not fit: nothing is queued then. */
    constexpr bool push(const CanId& id, std::uint8_t transferId, const std::uint8_t* payload,
                        std::size_t size) noexcept
    {
        const std::size_t frames = framesFor(size);
        const bool fits = frames <= (Capacity - count_);
        if (fits) {
            const std::uint32_t raw = encodeId(id);
            const bool multi = frames > 1U;
            TransferCrc crc;
            crc.add(payload, size);
            const std::size_t total = multi ? (size + transferCrcSize) : size;
            std::size_t offset = 0U;

            for (std::size_t index = 0U; index < frames; ++index) {
                Frame& frame = frames_[(first_ + count_) % Capacity];
                frame.id = raw;
                std::size_t used = 0U;
                while ((used < framePayload) && (offset < total)) {
                    std::uint8_t byte = 0U;
                    if (offset < size) {
                        byte = payload[offset];
                    } else if (offset == size) {
                        byte = static_cast<std::uint8_t>(crc.value() >> 8U);
                    } else {
                        byte = static_cast<std::uint8_t>(crc.value() & 0xFFU);
                    }
                    frame.data[used] = byte;
                    ++used;
                    ++offset;
                }
                /* The toggle bit is 1 in the first frame, then alternates. */
                frame.data[used] = encodeTail(
                    Tail{index == 0U, (index + 1U) == frames, (index % 2U) == 0U, transferId});
                frame.size = static_cast<std::uint8_t>(used + 1U);
                ++count_;
            }
        }
        return fits;
    }

    constexpr bool empty() const noexcept { return count_ == 0U; }
    constexpr std::size_t size() const noexcept { return count_; }

    /* The oldest frame. Only while the queue is not empty. */
    constexpr const Frame& front() const noexcept { return frames_[first_]; }

    constexpr void pop() noexcept
    {
        if (count_ != 0U) {
            first_ = (first_ + 1U) % Capacity;
            --count_;
        }
    }

    constexpr void clear() noexcept { count_ = 0U; }

private:
    Frame frames_[Capacity] = {};
    std::size_t first_ = 0U;
    std::size_t count_ = 0U;
};

}  /* namespace nexus::cyphal */

#endif
