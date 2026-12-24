/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/node/file_client.hpp
 * @brief     Asks the file server for what the update wants, with a time-out and retries.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-01, SW-18
 *
 * One request at a time. Each try has a new transfer-ID, so a late answer to an earlier try is not
 * taken for the answer to this one. After the last try the update is told that the server is lost.
 *
 * It builds requests and takes responses; the node (node.hpp) sends and receives them.
 */

#ifndef NEXUS_SRC_NODE_FILE_CLIENT_HPP
#define NEXUS_SRC_NODE_FILE_CLIENT_HPP

#include <cstddef>
#include <cstdint>

#include "nexus/cyphal/can_id.hpp"
#include "nexus/cyphal/frame.hpp"
#include "nexus/cyphal/types/file.hpp"
#include "nexus_can_matrix.h"
#include "update/update.hpp"

namespace nexus::fbl::node {

/* Three tries of 1 s: the FBL gives up before the 10 s of the flashing client (SW-18). */
inline constexpr std::uint32_t requestTimeoutMs = 1000U;
inline constexpr std::uint32_t requestTries = 3U;

class FileClient {
public:
    /* The server and the path of the file, for the requests from now on. The path is copied. */
    void open(std::uint8_t server, const cyphal::Bytes& path) noexcept
    {
        server_ = server;
        pathLength_ = (path.size < cyphal::file::pathCapacity) ? path.size : cyphal::file::pathCapacity;
        for (std::size_t index = 0U; index < pathLength_; ++index) {
            path_[index] = path.data[index];
        }
        pending_ = update::Want::nothing;
    }

    bool isOpen(std::uint8_t server, const cyphal::Bytes& path) const noexcept
    {
        return (server_ == server) && cyphal::equal(this->path(), path);
    }

    /* Sends what the update wants when nothing is on its way, and handles a missing answer.
     * send(service, server, transferId, writer) queues a request and is false when it cannot. */
    template <class Updater, class Send>
    void poll(Updater& updater, std::uint32_t nowMs, const Send& send) noexcept
    {
        const update::Want wanted = updater.want();
        if (wanted == update::Want::nothing) {
            pending_ = update::Want::nothing;
        } else if (pending_ != wanted) {
            tries_ = 0U;
            request(updater, wanted, nowMs, send);
        } else if ((nowMs - sentMs_) >= requestTimeoutMs) {
            if (tries_ < requestTries) {
                request(updater, wanted, nowMs, send);
            } else {
                pending_ = update::Want::nothing;
                updater.serverLost();
            }
        } else {
            /* The answer is on its way. */
        }
    }

    /* A response addressed to this node. One that answers no pending request is ignored. */
    template <class Updater>
    void response(Updater& updater, const cyphal::CanId& id, std::uint8_t transferId,
                  const cyphal::Bytes& payload) noexcept
    {
        const bool expected = (pending_ != update::Want::nothing) && (id.source == server_) &&
                              (id.port == service(pending_)) && (transferId == transferId_);
        if (expected) {
            const update::Want answered = pending_;
            pending_ = update::Want::nothing;
            if (answered == update::Want::size) {
                const cyphal::file::InfoResponse info = cyphal::file::deserializeInfoResponse(payload);
                updater.sizeReceived((info.error == cyphal::file::errorOk) && info.isFile && info.isReadable,
                                     info.size);
            } else {
                const cyphal::file::ReadResponse read = cyphal::file::deserializeReadResponse(payload);
                updater.blockReceived((read.error == cyphal::file::errorOk) && read.wellFormed,
                                      read.data.data, read.data.size);
            }
        }
    }

private:
    static constexpr std::uint16_t service(update::Want want) noexcept
    {
        return (want == update::Want::size) ? std::uint16_t{NEXUS_CAN_SERVICE_FILE_GET_INFO}
                                            : std::uint16_t{NEXUS_CAN_SERVICE_FILE_READ};
    }

    cyphal::Bytes path() const noexcept { return cyphal::Bytes{path_, pathLength_}; }

    template <class Updater, class Send>
    void request(const Updater& updater, update::Want wanted, std::uint32_t nowMs, const Send& send) noexcept
    {
        const std::uint8_t next = static_cast<std::uint8_t>((transferId_ + 1U) & cyphal::transferIdMask);
        bool sent = false;
        if (wanted == update::Want::size) {
            sent = send(service(wanted), server_, next, cyphal::file::serializeInfoRequest(path()));
        } else {
            sent = send(service(wanted), server_, next,
                        cyphal::file::serializeReadRequest(updater.offset(), path()));
        }
        /* No room to send: the next poll tries again, and it does not count as a try. */
        if (sent) {
            transferId_ = next;
            pending_ = wanted;
            sentMs_ = nowMs;
            ++tries_;
        }
    }

    std::uint8_t path_[cyphal::file::pathCapacity] = {};
    std::size_t pathLength_ = 0U;
    std::uint32_t sentMs_ = 0U;
    std::uint32_t tries_ = 0U;
    update::Want pending_ = update::Want::nothing;
    std::uint8_t server_ = 0U;
    /* One counter for the two services: each session still sees its transfer-ID change each time. */
    std::uint8_t transferId_ = 0U;
};

}  /* namespace nexus::fbl::node */

#endif
