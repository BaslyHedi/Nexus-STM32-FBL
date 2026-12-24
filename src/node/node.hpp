/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/node/node.hpp
 * @brief     The Cyphal node of the FBL: the heartbeat, the services it answers, the update it runs.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-01, SW-13, SW-14, SW-16, SW-18
 *
 * poll() is one pass: take the frames received, answer, advance the update, ask the file server,
 * publish the heartbeat, hand frames to the controller. It never waits.
 *
 * A frame that the bus does not take, with the cable pulled for instance, would keep the queue
 * full of old transfers. After staleMs without progress the queue is dropped.
 */

#ifndef NEXUS_SRC_NODE_NODE_HPP
#define NEXUS_SRC_NODE_NODE_HPP

#include <cstddef>
#include <cstdint>

#include "image/image.hpp"
#include "nexus/cyphal/can_id.hpp"
#include "nexus/cyphal/receive.hpp"
#include "nexus/cyphal/transmit.hpp"
#include "nexus/cyphal/types/execute_command.hpp"
#include "nexus/cyphal/types/file.hpp"
#include "nexus/cyphal/types/node.hpp"
#include "nexus/cyphal/types/registers.hpp"
#include "nexus_can_matrix.h"
#include "node/file_client.hpp"
#include "port/port.hpp"

namespace nexus::fbl::node {

inline constexpr std::uint8_t nodeId = NEXUS_CAN_NODE_RT;

/* What the node reports about itself. It does not change while the FBL runs. */
struct Identity {
    std::uint8_t uniqueId[cyphal::node::uniqueIdSize] = {};
    image::Version bootloader = {};
    image::Version application = {};  /* of size 0 without a valid application */
};

template <class Can, class Updater>
class Node {
    static_assert(port::isCan<Can>, "Node: Can does not meet src/port/port.hpp");

public:
    Node(Updater& updater, const Identity& identity) noexcept : updater_(updater), identity_(identity) {}

    /* Starts an update from the given server: a request of the bus, or one the application left. */
    void beginUpdate(std::uint8_t server, const cyphal::Bytes& path) noexcept
    {
        client_.open(server, path);
        updater_.start();
    }

    void poll(std::uint32_t nowMs) noexcept
    {
        receive(nowMs);
        updater_.step();
        client_.poll(updater_, nowMs,
                     [this](std::uint16_t service, std::uint8_t server, std::uint8_t transferId,
                            const auto& payload) {
                         return queue_.push(cyphal::CanId{cyphal::Kind::request, NEXUS_CAN_PRIORITY, service,
                                                          server, nodeId},
                                            transferId, payload.data(), payload.size());
                     });
        heartbeat(nowMs);
        transmit(nowMs);
    }

    /* True when each queued frame has been handed to the controller. */
    bool drained() const noexcept { return queue_.empty(); }

private:
    /* The longest transfer is a request for a block, or the node info: 38 frames. */
    static constexpr std::size_t queueFrames = 64U;
    static_assert(cyphal::framesFor(cyphal::file::readRequestCapacity) < queueFrames, "node: the queue holds a request");
    static constexpr std::size_t requestCapacity = 2U + 1U + cyphal::file::pathCapacity;
    static constexpr std::size_t framesPerPoll = 8U;
    static constexpr std::uint32_t staleMs = 1000U;

    void receive(std::uint32_t nowMs) noexcept
    {
        cyphal::Frame frame;
        std::size_t size = 0U;
        for (std::size_t count = 0U; (count < framesPerPoll) && Can::receive(frame.id, frame.data, size); ++count) {
            frame.size = static_cast<std::uint8_t>(size);
            cyphal::CanId id;
            if (cyphal::decodeId(frame.id, id) && (id.destination == nodeId)) {
                if ((id.kind == cyphal::Kind::request) && requests_.accept(id, frame, nowMs)) {
                    serve(requests_.id(), requests_.transferId(),
                          cyphal::Bytes{requests_.data(), requests_.size()});
                } else if ((id.kind == cyphal::Kind::response) && responses_.accept(id, frame, nowMs)) {
                    client_.response(updater_, responses_.id(), responses_.transferId(),
                                     cyphal::Bytes{responses_.data(), responses_.size()});
                } else {
                    /* More frames to come, or a message: the FBL subscribes to none. */
                }
            }
        }
    }

    void serve(const cyphal::CanId& id, std::uint8_t transferId, const cyphal::Bytes& payload) noexcept
    {
        if (id.port == NEXUS_CAN_SERVICE_NODE_GET_INFO) {
            answer(id, transferId, cyphal::node::serialize(info()));
        } else if (id.port == NEXUS_CAN_SERVICE_EXECUTE_COMMAND) {
            answer(id, transferId,
                   cyphal::command::serialize(execute(id.source, cyphal::command::deserialize(payload))));
        } else if (id.port == NEXUS_CAN_SERVICE_REGISTER_ACCESS) {
            answer(id, transferId, readRegister(cyphal::registers::deserializeAccessRequest(payload)));
        } else if (id.port == NEXUS_CAN_SERVICE_REGISTER_LIST) {
            const std::uint16_t index = cyphal::registers::deserializeListRequest(payload);
            answer(id, transferId, cyphal::registers::serializeListResponse(registerName(index)));
        } else {
            /* A service the FBL does not have: no answer, as the specification asks. */
        }
    }

    template <class Payload>
    void answer(const cyphal::CanId& request, std::uint8_t transferId, const Payload& payload) noexcept
    {
        /* A full queue loses the answer. The client asks again. */
        static_cast<void>(queue_.push(
            cyphal::CanId{cyphal::Kind::response, request.priority, request.port, request.source, nodeId},
            transferId, payload.data(), payload.size()));
    }

    cyphal::command::Status execute(std::uint8_t source, const cyphal::command::Request& request) noexcept
    {
        cyphal::command::Status status = cyphal::command::Status::success;
        if (request.command != cyphal::command::beginSoftwareUpdate) {
            status = cyphal::command::Status::badCommand;
        } else if (request.parameter.size == 0U) {
            status = cyphal::command::Status::badParameter;
        } else if (updater_.done()) {
            /* The new application is about to start. */
            status = cyphal::command::Status::badState;
        } else if (updater_.running() && client_.isOpen(source, request.parameter)) {
            /* The same file from the same server: the update goes on. */
        } else {
            beginUpdate(source, request.parameter);
        }
        return status;
    }

    /* The application as the bus sees it: none once its region has been touched. */
    image::Version application() const noexcept
    {
        return updater_.regionTouched() ? image::Version{} : identity_.application;
    }

    cyphal::node::Info info() const noexcept
    {
        const image::Version version = application();
        cyphal::node::Info info;
        info.hardware = cyphal::node::Version{1U, 0U};
        info.software = cyphal::node::Version{image::versionNumber(version, NEXUS_RECORD_MAJOR_OFFSET),
                                              image::versionNumber(version, NEXUS_RECORD_MINOR_OFFSET)};
        for (std::size_t index = 0U; index < cyphal::node::uniqueIdSize; ++index) {
            info.uniqueId[index] = identity_.uniqueId[index];
        }
        info.name = cyphal::Bytes{nodeName, sizeof(nodeName) - 1U};
        return info;
    }

    static cyphal::Bytes registerName(std::uint16_t index) noexcept
    {
        cyphal::Bytes name;
        if (index == 0U) {
            name = cyphal::Bytes{bootloaderRegister, sizeof(bootloaderRegister) - 1U};
        } else if (index == 1U) {
            name = cyphal::Bytes{applicationRegister, sizeof(applicationRegister) - 1U};
        } else {
            /* Past the last register: an empty name. */
        }
        return name;
    }

    auto readRegister(const cyphal::Bytes& name) const noexcept
    {
        const image::Version app = application();
        auto response = cyphal::registers::serializeMissing();
        if (cyphal::equal(name, registerName(0U))) {
            response = cyphal::registers::serializeText(
                cyphal::Bytes{identity_.bootloader.text, identity_.bootloader.size});
        } else if (cyphal::equal(name, registerName(1U))) {
            response = cyphal::registers::serializeText(cyphal::Bytes{app.text, app.size});
        } else {
            /* No such register: the empty value. */
        }
        return response;
    }

    void heartbeat(std::uint32_t nowMs) noexcept
    {
        if (!published_ || ((nowMs - heartbeatMs_) >= NEXUS_CAN_HEARTBEAT_PERIOD_MS)) {
            /* One period after the last due time, not after now, so the rate does not drift. */
            heartbeatMs_ = published_ ? (heartbeatMs_ + NEXUS_CAN_HEARTBEAT_PERIOD_MS) : nowMs;
            published_ = true;
            const update::Status status = updater_.status();
            cyphal::node::Heartbeat beat;
            beat.uptimeS = uptimeS_;
            beat.mode = cyphal::node::Mode::softwareUpdate;
            beat.statusCode = static_cast<std::uint8_t>(status);
            const auto payload = cyphal::node::serialize(beat);
            static_cast<void>(queue_.push(cyphal::CanId{cyphal::Kind::message, NEXUS_CAN_PRIORITY,
                                                        NEXUS_CAN_SUBJECT_HEARTBEAT, 0U, nodeId},
                                          heartbeatId_, payload.data(), payload.size()));
            heartbeatId_ = static_cast<std::uint8_t>((heartbeatId_ + 1U) & cyphal::transferIdMask);
            ++uptimeS_;
        }
    }

    void transmit(std::uint32_t nowMs) noexcept
    {
        bool taken = true;
        while (taken && !queue_.empty()) {
            const cyphal::Frame& frame = queue_.front();
            taken = Can::transmit(frame.id, frame.data, frame.size);
            if (taken) {
                queue_.pop();
                progressMs_ = nowMs;
            }
        }
        if (queue_.empty()) {
            progressMs_ = nowMs;
        } else if ((nowMs - progressMs_) >= staleMs) {
            queue_.clear();
            Can::cancel();
            progressMs_ = nowMs;
        } else {
            /* The controller is still sending. */
        }
    }

    /* The strings of the CAN matrix as bytes, without a cast. */
    static constexpr std::uint8_t nodeName[] = {NEXUS_CAN_NODE_NAME_RT};
    static constexpr std::uint8_t bootloaderRegister[] = {NEXUS_CAN_REGISTER_VERSION_BOOTLOADER};
    static constexpr std::uint8_t applicationRegister[] = {NEXUS_CAN_REGISTER_VERSION_APPLICATION};

    Updater& updater_;
    const Identity& identity_;
    FileClient client_ = {};
    cyphal::Receiver<requestCapacity> requests_{cyphal::transferIdTimeoutMs};
    cyphal::Receiver<cyphal::file::readResponseCapacity> responses_{0U};
    cyphal::TransmitQueue<queueFrames> queue_ = {};
    std::uint32_t progressMs_ = 0U;
    std::uint32_t heartbeatMs_ = 0U;
    std::uint32_t uptimeS_ = 0U;
    std::uint8_t heartbeatId_ = 0U;
    bool published_ = false;
};

}  /* namespace nexus::fbl::node */

#endif
