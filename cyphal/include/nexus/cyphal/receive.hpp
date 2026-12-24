/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/receive.hpp
 * @brief     Rebuilds one transfer at a time from its frames.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, sections 4.1.1.7, 4.1.4 and 4.2.2. The rules:
 *
 * - One transfer at a time. While one is being received, the start of a transfer of another session
 *   is ignored, unless the one in progress has been silent for the transfer-ID timeout.
 * - A start frame of the same session replaces the transfer in progress: the sender started again.
 * - A transfer with the transfer-ID of the last one delivered, in the same session and within the
 *   timeout, is a duplicate and is dropped. For responses the specification asks for a timeout of 0,
 *   which accepts each of them: the caller matches the transfer-ID with its request.
 * - A frame out of order is ignored. When a frame is lost, the toggle bit or the CRC shows it.
 * - A payload longer than the buffer is cut, as the specification allows. Its CRC is still checked.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_RECEIVE_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_RECEIVE_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/can_id.hpp"
#include "nexus/cyphal/frame.hpp"
#include "nexus/cyphal/transfer_crc.hpp"
#include "nexus/cyphal/transmit.hpp"

namespace nexus::cyphal {

/* The specification leaves the transfer-ID timeout to the implementation, section 4.1.4.1. 2 s is
 * the default of libcanard. */
inline constexpr std::uint32_t transferIdTimeoutMs = 2000U;

template <std::size_t Capacity>
class Receiver {
public:
    /* duplicateTimeoutMs: transferIdTimeoutMs for requests, 0 for responses. */
    explicit constexpr Receiver(std::uint32_t duplicateTimeoutMs) noexcept
        : duplicateTimeoutMs_(duplicateTimeoutMs)
    {
    }

    /* Takes one frame, whose identifier is already decoded. True when it completes a transfer:
     * id(), transferId(), data() and size() then describe it, until the next call. */
    constexpr bool accept(const CanId& id, const Frame& frame, std::uint32_t nowMs) noexcept
    {
        bool complete = false;
        if ((frame.size != 0U) && (frame.size <= frameCapacity)) {
            const Tail tail = decodeTail(frame.data[frame.size - 1U]);
            /* Each frame but the last is full. */
            if (tail.end || (frame.size == frameCapacity)) {
                if (tail.start) {
                    begin(id, tail, nowMs);
                }
                if (active_ && sameSession(id_, id) && (tail.transferId == transferId_) &&
                    (tail.toggle == toggle_)) {
                    append(frame, nowMs);
                    if (tail.end) {
                        complete = finish(tail.start, nowMs);
                    }
                }
            }
        }
        return complete;
    }

    constexpr const CanId& id() const noexcept { return id_; }
    constexpr std::uint8_t transferId() const noexcept { return transferId_; }
    constexpr const std::uint8_t* data() const noexcept { return buffer_; }
    constexpr std::size_t size() const noexcept { return size_; }

private:
    static constexpr bool sameSession(const CanId& a, const CanId& b) noexcept
    {
        return (a.kind == b.kind) && (a.port == b.port) && (a.source == b.source) &&
               (a.destination == b.destination);
    }

    constexpr void begin(const CanId& id, const Tail& tail, std::uint32_t nowMs) noexcept
    {
        const bool occupied =
            active_ && !sameSession(id_, id) && ((nowMs - lastFrameMs_) < transferIdTimeoutMs);
        const bool duplicate = delivered_ && sameSession(lastId_, id) &&
                               (lastTransferId_ == tail.transferId) &&
                               ((nowMs - deliveredMs_) < duplicateTimeoutMs_);
        /* The toggle bit of a start frame is 1. A 0 is a frame of the protocol before Cyphal. */
        if (!occupied && !duplicate && tail.toggle) {
            active_ = true;
            id_ = id;
            transferId_ = tail.transferId;
            toggle_ = true;
            size_ = 0U;
            total_ = 0U;
            crc_ = TransferCrc();
        }
    }

    constexpr void append(const Frame& frame, std::uint32_t nowMs) noexcept
    {
        const std::size_t count = static_cast<std::size_t>(frame.size) - 1U;
        crc_.add(frame.data, count);
        for (std::size_t index = 0U; index < count; ++index) {
            if (total_ < Capacity) {
                buffer_[total_] = frame.data[index];
            }
            ++total_;
        }
        toggle_ = !toggle_;
        lastFrameMs_ = nowMs;
    }

    constexpr bool finish(bool single, std::uint32_t nowMs) noexcept
    {
        bool valid = true;
        std::size_t payload = total_;
        if (!single) {
            /* The CRC over the payload and its own CRC is 0. */
            valid = (total_ >= transferCrcSize) && (crc_.value() == 0U);
            payload = valid ? (total_ - transferCrcSize) : 0U;
        }
        size_ = (payload < Capacity) ? payload : Capacity;
        active_ = false;
        if (valid) {
            delivered_ = true;
            lastId_ = id_;
            lastTransferId_ = transferId_;
            deliveredMs_ = nowMs;
        }
        return valid;
    }

    std::uint32_t duplicateTimeoutMs_;
    std::uint8_t buffer_[Capacity] = {};
    std::size_t size_ = 0U;
    std::size_t total_ = 0U;
    TransferCrc crc_ = {};
    CanId id_ = {};
    std::uint32_t lastFrameMs_ = 0U;
    std::uint8_t transferId_ = 0U;
    bool toggle_ = true;
    bool active_ = false;

    /* The last transfer delivered, to recognise its duplicate. */
    CanId lastId_ = {};
    std::uint32_t deliveredMs_ = 0U;
    std::uint8_t lastTransferId_ = 0U;
    bool delivered_ = false;
};

}  /* namespace nexus::cyphal */

#endif
