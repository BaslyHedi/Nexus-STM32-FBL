/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/tests/transport_tests.cpp
 * @brief     Host tests of the CAN identifier, the segmentation and the reassembly.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02
 *
 * The expected frames are the examples of the Cyphal Specification v1.0, section 4.2.3.
 */

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "nexus/cyphal/can_id.hpp"
#include "nexus/cyphal/receive.hpp"
#include "nexus/cyphal/transmit.hpp"

using namespace nexus::cyphal;

namespace {

/* The payload of the node info response in the specification, without its CRC. */
std::vector<std::uint8_t> nodeInfoPayload()
{
    std::vector<std::uint8_t> payload{1, 0, 0, 0, 1, 0};
    payload.resize(30U, 0U);
    payload.push_back(0x24);
    for (const char c : std::string("org.uavcan.pyuavcan.demo.basic_usage")) {
        payload.push_back(static_cast<std::uint8_t>(c));
    }
    payload.push_back(0U);
    payload.push_back(0U);
    return payload;
}

constexpr CanId nodeInfoResponse{Kind::response, 4U, 430U, 123U, 42U};

std::vector<Frame> framesOf(const CanId& id, std::uint8_t transferId, const std::vector<std::uint8_t>& payload)
{
    TransmitQueue<64U> queue;
    REQUIRE(queue.push(id, transferId, payload.data(), payload.size()));
    std::vector<Frame> frames;
    while (!queue.empty()) {
        frames.push_back(queue.front());
        queue.pop();
    }
    return frames;
}

template <std::size_t Capacity>
bool feed(Receiver<Capacity>& receiver, const Frame& frame, std::uint32_t nowMs = 0U)
{
    CanId id;
    return decodeId(frame.id, id) && receiver.accept(id, frame, nowMs);
}

}  /* namespace */

TEST_CASE("the identifiers of the specification")
{
    CHECK(encodeId(CanId{Kind::message, 4U, 7509U, 0U, 42U}) == 0x107D552AU);
    CHECK(encodeId(CanId{Kind::request, 4U, 430U, 42U, 123U}) == 0x136B957BU);
    CHECK(encodeId(nodeInfoResponse) == 0x126BBDAAU);

    CanId id;
    REQUIRE(decodeId(0x126BBDAAU, id));
    CHECK(id.kind == Kind::response);
    CHECK(id.port == 430U);
    CHECK(id.destination == 123U);
    CHECK(id.source == 42U);
    CHECK(id.priority == 4U);
}

TEST_CASE("identifiers that are refused")
{
    CanId id;
    CHECK_FALSE(decodeId(0x11133775U, id));               /* the anonymous message of the specification */
    CHECK_FALSE(decodeId(0x107D552AU | (1U << 23U), id));  /* reserved bit 23 */
    CHECK_FALSE(decodeId(0x107D552AU | (1U << 7U), id));   /* reserved bit 7 */
    CHECK(decodeId(0x107D552AU & ~(3U << 21U), id));       /* bits 21 and 22 are ignored */
}

TEST_CASE("the filter lets through the services of one node only")
{
    const Filter filter = serviceFilter(10U);
    const auto passes = [&](const CanId& id) { return (encodeId(id) & filter.mask) == (filter.id & filter.mask); };
    CHECK(passes(CanId{Kind::request, 4U, 435U, 10U, 126U}));
    CHECK(passes(CanId{Kind::response, 0U, 408U, 10U, 21U}));
    CHECK_FALSE(passes(CanId{Kind::request, 4U, 435U, 20U, 126U}));
    CHECK_FALSE(passes(CanId{Kind::message, 4U, 7509U, 0U, 10U}));
}

TEST_CASE("a single-frame transfer is the heartbeat of the specification")
{
    const auto frames = framesOf(CanId{Kind::message, 4U, 7509U, 0U, 42U}, 1U, {1, 0, 0, 0, 0, 1, 0xA1});
    REQUIRE(frames.size() == 1U);
    const std::uint8_t expected[] = {1, 0, 0, 0, 0, 1, 0xA1, 0xE1};
    CHECK(frames[0].size == 8U);
    for (std::size_t i = 0U; i < 8U; ++i) {
        CHECK(frames[0].data[i] == expected[i]);
    }
}

TEST_CASE("a multi-frame transfer is the node info of the specification")
{
    const auto frames = framesOf(nodeInfoResponse, 1U, nodeInfoPayload());
    REQUIRE(frames.size() == 11U);
    CHECK(frames[0].data[7] == 0xA1U);
    CHECK(frames[1].data[7] == 0x01U);
    CHECK(frames[2].data[7] == 0x21U);
    CHECK(frames[9].data[6] == 0x9AU);
    CHECK(frames[9].data[7] == 0x01U);
    CHECK(frames[10].size == 2U);
    CHECK(frames[10].data[0] == 0xE7U);
    CHECK(frames[10].data[1] == 0x61U);
}

TEST_CASE("each payload size comes back as it was sent")
{
    for (std::size_t size = 0U; size <= 270U; ++size) {
        std::vector<std::uint8_t> payload(size);
        for (std::size_t i = 0U; i < size; ++i) {
            payload[i] = static_cast<std::uint8_t>(i * 7U);
        }
        Receiver<300U> receiver(0U);
        const auto frames = framesOf(nodeInfoResponse, 5U, payload);
        CHECK(frames.size() == framesFor(size));
        for (std::size_t i = 0U; i < frames.size(); ++i) {
            CHECK(feed(receiver, frames[i]) == ((i + 1U) == frames.size()));
        }
        REQUIRE(receiver.size() == size);
        CHECK(std::vector<std::uint8_t>(receiver.data(), receiver.data() + size) == payload);
        CHECK(receiver.transferId() == 5U);
    }
}

TEST_CASE("a transfer does not enter a queue without room for it")
{
    TransmitQueue<4U> queue;
    const std::vector<std::uint8_t> payload(20U);  /* 4 frames */
    CHECK(queue.push(nodeInfoResponse, 0U, payload.data(), payload.size()));
    CHECK_FALSE(queue.push(nodeInfoResponse, 1U, payload.data(), 1U));
    CHECK(queue.size() == 4U);
    queue.pop();
    CHECK(queue.push(nodeInfoResponse, 1U, payload.data(), 1U));
}

TEST_CASE("a lost, repeated or damaged frame")
{
    const auto frames = framesOf(nodeInfoResponse, 1U, nodeInfoPayload());

    SUBCASE("each lost frame loses the transfer, and the next one arrives")
    {
        for (std::size_t lost = 0U; lost < frames.size(); ++lost) {
            Receiver<300U> receiver(transferIdTimeoutMs);
            for (std::size_t i = 0U; i < frames.size(); ++i) {
                if (i != lost) {
                    CHECK_FALSE(feed(receiver, frames[i]));
                }
            }
            bool complete = false;
            for (const Frame& frame : framesOf(nodeInfoResponse, 2U, nodeInfoPayload())) {
                complete = feed(receiver, frame);
            }
            CHECK(complete);
        }
    }
    SUBCASE("two lost frames in a row pass the toggle bit and fail the CRC")
    {
        Receiver<300U> receiver(0U);
        for (std::size_t i = 0U; i < frames.size(); ++i) {
            if ((i != 3U) && (i != 4U)) {
                CHECK_FALSE(feed(receiver, frames[i]));
            }
        }
    }
    SUBCASE("a frame sent twice counts once")
    {
        Receiver<300U> receiver(0U);
        bool complete = false;
        for (const Frame& frame : frames) {
            complete = feed(receiver, frame);
            CHECK_FALSE(feed(receiver, frame));
        }
        CHECK(complete);
        CHECK(receiver.size() == nodeInfoPayload().size());
    }
    SUBCASE("a changed byte fails the CRC")
    {
        auto damaged = frames;
        damaged[5].data[2] ^= 1U;
        Receiver<300U> receiver(0U);
        for (const Frame& frame : damaged) {
            CHECK_FALSE(feed(receiver, frame));
        }
    }
}

TEST_CASE("a duplicate transfer")
{
    const auto frames = framesOf(CanId{Kind::request, 4U, 435U, 10U, 126U}, 3U, {1, 2, 3});
    Receiver<300U> requests(transferIdTimeoutMs);
    CHECK(feed(requests, frames[0], 100U));
    CHECK_FALSE(feed(requests, frames[0], 200U));
    CHECK(feed(requests, frames[0], 100U + transferIdTimeoutMs));

    Receiver<300U> responses(0U);
    CHECK(feed(responses, frames[0], 100U));
    CHECK(feed(responses, frames[0], 100U));
}

TEST_CASE("one session at a time")
{
    const std::vector<std::uint8_t> payload(20U, 9U);
    const auto first = framesOf(CanId{Kind::request, 4U, 435U, 10U, 126U}, 0U, payload);
    const auto second = framesOf(CanId{Kind::request, 4U, 384U, 10U, 21U}, 0U, payload);
    Receiver<300U> receiver(transferIdTimeoutMs);

    CHECK_FALSE(feed(receiver, first[0], 0U));
    SUBCASE("another session does not disturb the one in progress")
    {
        for (const Frame& frame : second) {
            CHECK_FALSE(feed(receiver, frame, 1U));
        }
        CHECK_FALSE(feed(receiver, first[1], 2U));
        CHECK_FALSE(feed(receiver, first[2], 2U));
        CHECK(feed(receiver, first[3], 2U));
        CHECK(receiver.id().source == 126U);
    }
    SUBCASE("a session that went silent gives way")
    {
        bool complete = false;
        for (const Frame& frame : second) {
            complete = feed(receiver, frame, transferIdTimeoutMs);
        }
        CHECK(complete);
        CHECK(receiver.id().source == 21U);
    }
}

TEST_CASE("a payload longer than the buffer is cut, and its CRC still checked")
{
    const std::vector<std::uint8_t> payload(50U, 7U);
    auto frames = framesOf(nodeInfoResponse, 0U, payload);
    Receiver<10U> receiver(0U);
    bool complete = false;
    for (const Frame& frame : frames) {
        complete = feed(receiver, frame);
    }
    CHECK(complete);
    CHECK(receiver.size() == 10U);

    frames[6].data[0] ^= 1U;
    for (const Frame& frame : frames) {
        CHECK_FALSE(feed(receiver, frame));
    }
}

TEST_CASE("frames that are not Cyphal")
{
    Receiver<10U> receiver(0U);
    CanId id{Kind::request, 4U, 430U, 10U, 126U};
    Frame frame;
    CHECK_FALSE(receiver.accept(id, frame, 0U));  /* no tail byte */
    frame.size = 1U;
    frame.data[0] = 0xC0U;  /* toggle bit 0 in a start frame: the protocol before Cyphal */
    CHECK_FALSE(receiver.accept(id, frame, 0U));
    frame.data[0] = 0xE0U;
    CHECK(receiver.accept(id, frame, 0U));
}
