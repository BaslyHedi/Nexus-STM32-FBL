/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      tests/node_tests.cpp
 * @brief     Host tests of the whole flashing sequence: a flashing client against the node of the FBL.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-01, SW-13, SW-16, SW-18
 *
 * The client is written here and speaks frames. Time is simulated: one pass of the node is 1 ms.
 */

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "fakes/fakes.hpp"
#include "fakes/images.hpp"
#include "nexus/cyphal/receive.hpp"
#include "nexus/cyphal/transmit.hpp"
#include "node/node.hpp"
#include "update/update.hpp"

using namespace nexus;
using namespace nexus::fbl;
using namespace nexus::fbl::tests;
using update::Status;

namespace {

using Vector = std::vector<std::uint8_t>;
using Updater = update::Update<FakeFlash, FakeCrc>;
using TestNode = node::Node<FakeCan, Updater>;

constexpr std::uint8_t clientId = NEXUS_CAN_NODE_TESTER;

Vector text(const std::string& s) { return Vector(s.begin(), s.end()); }

struct Transfer {
    cyphal::CanId id;
    std::uint8_t transferId;
    Vector payload;
};

/* The FBL and a flashing client on one bus. */
struct Bench {
    Updater updater;
    node::Identity identity;
    TestNode node{updater, identity};
    std::uint32_t nowMs = 0xFFFFF000U;  /* the clock wraps early in each test */

    Image file;
    std::string path = "app.bin";
    bool serving = true;
    int dropResponses = 0;      /* the next ones are lost */
    int infoRequests = 0;
    std::vector<std::uint64_t> offsets;
    std::uint16_t readError = 0U;
    std::uint64_t announced = 0U;  /* instead of the size of the file, when not 0 */

    std::vector<Transfer> responses;  /* to the requests of the client */
    std::vector<Vector> heartbeats;
    std::vector<std::uint8_t> codes;  /* each status code of the machine, when it changes */
    cyphal::Receiver<600U> fromServices{0U};
    cyphal::Receiver<600U> fromMessages{0U};

    explicit Bench(bool withApplication = false)
    {
        FakeFlash::reset();
        FakeCan::reset();
        install(makeImage(0x1000U, "FBL_Nexus_v1_00-01-00"), NEXUS_FBL_FLASH_ORIGIN);
        identity.bootloader = image::readVersion<FakeFlash>(NEXUS_FBL_FLASH_ORIGIN);
        if (withApplication) {
            install(makeImage(0x1000U, "APP_Nexus_v1_07-08-09"));
            identity.application = image::readVersion<FakeFlash>(NEXUS_APP_FLASH_ORIGIN);
        }
        identity.uniqueId[0] = 0xABU;
    }

    void send(const cyphal::CanId& id, std::uint8_t transferId, const Vector& payload)
    {
        cyphal::TransmitQueue<100U> queue;
        REQUIRE(queue.push(id, transferId, payload.data(), payload.size()));
        while (!queue.empty()) {
            if (FakeCan::connected) {
                FakeCan::toNode.push_back(queue.front());
            }
            queue.pop();
        }
    }

    void request(std::uint16_t service, const Vector& payload, std::uint8_t transferId = 0U,
                 std::uint8_t source = clientId)
    {
        send(cyphal::CanId{cyphal::Kind::request, 4U, service, node::nodeId, source}, transferId, payload);
    }

    void requestUpdate(const std::string& name, std::uint8_t transferId = 0U, std::uint8_t source = clientId)
    {
        Vector payload{0xFD, 0xFF, static_cast<std::uint8_t>(name.size())};
        const Vector bytes = text(name);
        payload.insert(payload.end(), bytes.begin(), bytes.end());
        request(NEXUS_CAN_SERVICE_EXECUTE_COMMAND, payload, transferId, source);
    }

    void serve(const Transfer& ask)
    {
        const bool info = ask.id.port == NEXUS_CAN_SERVICE_FILE_GET_INFO;
        const std::size_t pathAt = info ? 0U : 5U;
        const std::string asked(ask.payload.begin() + static_cast<long>(pathAt) + 1, ask.payload.end());
        CHECK(asked == path);
        CHECK(ask.payload.at(pathAt) == path.size());
        std::uint64_t offset = 0U;
        for (std::size_t i = 0U; !info && (i < 5U); ++i) {
            offset |= static_cast<std::uint64_t>(ask.payload[i]) << (8U * i);
        }
        if (info) {
            ++infoRequests;
        } else {
            offsets.push_back(offset);
        }
        if (serving && (dropResponses == 0)) {
            Vector out;
            if (info) {
                const std::uint64_t size = (announced != 0U) ? announced : file.size();
                out = {0, 0};
                for (std::size_t i = 0U; i < 5U; ++i) {
                    out.push_back(static_cast<std::uint8_t>(size >> (8U * i)));
                }
                out.insert(out.end(), {0, 0, 0, 0, 0, 5});
            } else {
                const std::size_t begin = std::min<std::size_t>(offset, file.size());
                const std::size_t count = std::min<std::size_t>(256U, file.size() - begin);
                out = {static_cast<std::uint8_t>(readError), 0, static_cast<std::uint8_t>(count),
                       static_cast<std::uint8_t>(count >> 8U)};
                out.insert(out.end(), file.begin() + static_cast<long>(begin),
                           file.begin() + static_cast<long>(begin + count));
            }
            send(cyphal::CanId{cyphal::Kind::response, ask.id.priority, ask.id.port, node::nodeId, clientId},
                 ask.transferId, out);
        }
        dropResponses -= (dropResponses > 0) ? 1 : 0;
    }

    void pass()
    {
        node.poll(nowMs);
        ++nowMs;
        const std::uint8_t code = static_cast<std::uint8_t>(updater.status());
        if (codes.empty() || (codes.back() != code)) {
            codes.push_back(code);
        }
        const std::vector<cyphal::Frame> frames = FakeCan::fromNode;
        FakeCan::fromNode.clear();
        for (const cyphal::Frame& frame : frames) {
            cyphal::CanId id;
            REQUIRE(cyphal::decodeId(frame.id, id));
            CHECK(id.source == node::nodeId);
            auto& receiver = (id.kind == cyphal::Kind::message) ? fromMessages : fromServices;
            if (receiver.accept(id, frame, nowMs)) {
                const Transfer transfer{receiver.id(), receiver.transferId(),
                                        Vector(receiver.data(), receiver.data() + receiver.size())};
                if (id.kind == cyphal::Kind::message) {
                    heartbeats.push_back(transfer.payload);
                } else if (id.kind == cyphal::Kind::response) {
                    responses.push_back(transfer);
                } else {
                    serve(transfer);
                }
            }
        }
    }

    void run(int passes)
    {
        for (int i = 0; i < passes; ++i) {
            pass();
        }
    }

    /* Until the update ends one way or the other. */
    void finish()
    {
        for (int i = 0; (i < 200000) && updater.running(); ++i) {
            pass();
        }
        run(1200);
        CHECK_FALSE(updater.running());
        CHECK(FakeFlash::violations == 0);
    }

    void download(const Image& image)
    {
        file = image;
        requestUpdate(path);
        run(8);  /* the longest request is 38 frames, and a pass reads 8 */
        REQUIRE(responses.size() == 1U);
        CHECK(responses[0].payload == Vector{0, 0});
        finish();
    }

    std::string readRegister(const std::string& name, std::uint8_t transferId)
    {
        Vector payload{static_cast<std::uint8_t>(name.size())};
        const Vector bytes = text(name);
        payload.insert(payload.end(), bytes.begin(), bytes.end());
        payload.push_back(0U);
        responses.clear();
        request(NEXUS_CAN_SERVICE_REGISTER_ACCESS, payload, transferId);
        run(3);
        REQUIRE(responses.size() == 1U);
        const Vector& out = responses[0].payload;
        CHECK(out.at(7) == 2U);
        CHECK(out.at(8) == 1U);
        CHECK(out.size() == (11U + out.at(9)));
        return std::string(out.begin() + 11, out.end());
    }
};

Vector codesOf(std::initializer_list<Status> states)
{
    Vector codes;
    for (const Status state : states) {
        codes.push_back(static_cast<std::uint8_t>(state));
    }
    return codes;
}

}  /* namespace */

TEST_CASE("a download from the request to the checked image")
{
    /* A short last block, a last block of 16 bytes, an exact number of blocks, the largest image. */
    for (const std::size_t size : {0x1230U, 0x1210U, 0x2000U, 0x40000U}) {
        Bench bench;
        const Image image = makeImage(size);
        bench.download(image);
        CHECK(bench.updater.done());
        CHECK(installed(image));
        CHECK(bench.codes == codesOf({Status::idle, Status::erasing, Status::receiving, Status::checking}));
        CHECK(bench.infoRequests == 1);
        /* Each block once, in order; an exact number of blocks ends with an empty one. */
        REQUIRE(bench.offsets.size() == ((size / 256U) + 1U));
        for (std::size_t i = 0U; i < bench.offsets.size(); ++i) {
            CHECK(bench.offsets[i] == (i * 256U));
        }
        CHECK(FakeFlash::operations == static_cast<int>(32U + (size / 16U)));
    }
}

TEST_CASE("the heartbeat: once a second, in the software update mode, with the status code")
{
    Bench bench;
    bench.run(3500);
    REQUIRE(bench.heartbeats.size() == 4U);
    CHECK(bench.heartbeats[0] == Vector{0, 0, 0, 0, 0, 3, 0});
    CHECK(bench.heartbeats[3] == Vector{3, 0, 0, 0, 0, 3, 0});

    bench.file = makeImage(0x1000U);
    bench.file[0x900] ^= 1U;
    bench.requestUpdate(bench.path);
    bench.run(1);
    bench.finish();
    CHECK(bench.heartbeats.back().at(6) == NEXUS_CAN_STATUS_CRC_ERROR);
}

TEST_CASE("a request handed over by the application starts the same download")
{
    Bench bench;
    bench.file = makeImage(0x1000U);
    const Vector path = text(bench.path);
    bench.node.beginUpdate(clientId, cyphal::Bytes{path.data(), path.size()});
    bench.finish();
    CHECK(bench.updater.done());
    CHECK(bench.responses.empty());
}

TEST_CASE("failures before the erase leave the application alone")
{
    Bench bench(true);
    const Vector before = FakeFlash::memory;
    Status expected = Status::idle;
    bench.file = makeImage(0x1000U);
    SUBCASE("larger than the region") { bench.announced = 0x40001U; expected = Status::imageTooLarge; }
    SUBCASE("larger than 32 bits") { bench.announced = 0x100000000ULL; expected = Status::imageTooLarge; }
    SUBCASE("an empty file") { bench.file.clear(); expected = Status::fileError; }
    SUBCASE("no answer") { bench.serving = false; expected = Status::transferTimeout; }
    bench.requestUpdate(bench.path);
    bench.run(3);
    bench.finish();
    CHECK(bench.updater.status() == expected);
    CHECK(FakeFlash::operations == 0);
    CHECK(FakeFlash::memory == before);
    CHECK(bench.readRegister(NEXUS_CAN_REGISTER_VERSION_APPLICATION, 1U) == "APP_Nexus_v1_07-08-09");
}

TEST_CASE("failures during the download, and the next request that succeeds")
{
    Bench bench;
    Status expected = Status::idle;
    bench.file = makeImage(0x1000U);
    SUBCASE("a wrong CRC") { bench.file[0x800] ^= 1U; expected = Status::crcError; }
    SUBCASE("no record") { bench.file.assign(0x1000U, 0x11U); expected = Status::crcError; }
    SUBCASE("the file is shorter than announced") { bench.announced = 0x1100U; expected = Status::sizeMismatch; }
    SUBCASE("the file is longer than announced") { bench.announced = 0xF80U; expected = Status::sizeMismatch; }
    SUBCASE("longer than announced by whole blocks") { bench.announced = 0xF00U; expected = Status::sizeMismatch; }
    SUBCASE("a read error of the server") { bench.readError = 5U; expected = Status::fileError; }
    SUBCASE("an erase fails") { FakeFlash::failAt = 7; expected = Status::flashError; }
    SUBCASE("the last erase fails") { FakeFlash::failAt = 31; expected = Status::flashError; }
    SUBCASE("a write fails") { FakeFlash::failAt = 40; expected = Status::flashError; }
    SUBCASE("the last write fails") { FakeFlash::failAt = 32 + 255; expected = Status::flashError; }
    bench.requestUpdate(bench.path);
    bench.run(3);
    bench.finish();
    CHECK(bench.updater.status() == expected);
    CHECK(update::isFailure(bench.updater.status()));
    CHECK(bench.readRegister(NEXUS_CAN_REGISTER_VERSION_APPLICATION, 9U).empty());

    /* The failure stays until the next request, which clears it before the answer. */
    bench.run(5000);
    CHECK(bench.updater.status() == expected);
    bench.responses.clear();
    bench.codes.clear();
    bench.announced = 0U;
    bench.readError = 0U;
    FakeFlash::failAt = -1;
    bench.file = makeImage(0x1500U);
    bench.requestUpdate(bench.path, 1U);
    bench.run(1);
    REQUIRE(bench.responses.size() == 1U);
    CHECK_FALSE(update::isFailure(static_cast<Status>(bench.codes.front())));
    bench.finish();
    CHECK(bench.updater.done());
    CHECK(installed(bench.file));
}

TEST_CASE("lost answers: three tries, then the time-out")
{
    Bench bench;
    bench.file = makeImage(0x1000U);
    bench.requestUpdate(bench.path);
    SUBCASE("two lost answers do not stop the download")
    {
        bench.dropResponses = 2;
        bench.run(3);
        bench.finish();
        CHECK(bench.infoRequests == 3);
        CHECK(bench.updater.done());
    }
    SUBCASE("the server stops in the middle")
    {
        while (bench.offsets.size() < 5U) {
            bench.pass();
        }
        bench.serving = false;
        const std::size_t asked = bench.offsets.size();
        const std::uint32_t since = bench.nowMs;
        while (bench.updater.running()) {
            bench.pass();
        }
        CHECK(bench.updater.status() == Status::transferTimeout);
        CHECK((bench.nowMs - since) >= 2900U);
        CHECK((bench.nowMs - since) <= 3100U);
        CHECK(bench.offsets.size() <= (asked + 3U));
    }
}

TEST_CASE("the cable is pulled and put back")
{
    Bench bench;
    bench.file = makeImage(0x4000U);
    bench.requestUpdate(bench.path);
    while (bench.offsets.size() < 10U) {
        bench.pass();
    }
    FakeCan::connected = false;
    FakeCan::toNode.clear();
    bench.run(20000);
    CHECK(bench.updater.status() == Status::transferTimeout);
    CHECK(FakeCan::cancels > 0);

    FakeCan::connected = true;
    bench.heartbeats.clear();
    bench.responses.clear();
    bench.run(2100);
    /* The state of now, not a queue of old heartbeats. */
    REQUIRE(bench.heartbeats.size() >= 2U);
    CHECK(bench.heartbeats.size() <= 4U);
    CHECK(bench.heartbeats.back().at(6) == NEXUS_CAN_STATUS_TRANSFER_TIMEOUT);

    bench.requestUpdate(bench.path, 1U);
    bench.run(3);
    bench.finish();
    CHECK(bench.updater.done());
    CHECK(installed(bench.file));
}

TEST_CASE("a second request during an update")
{
    Bench bench;
    bench.file = makeImage(0x4000U);
    bench.requestUpdate(bench.path);
    while (bench.offsets.size() < 10U) {
        bench.pass();
    }
    SUBCASE("for the same file goes on")
    {
        bench.requestUpdate(bench.path, 1U);
        bench.finish();
        CHECK(bench.infoRequests == 1);
    }
    SUBCASE("for another file starts again, whatever the flash is doing")
    {
        FakeFlash::busyPolls = 7;
        bench.run(5);
        bench.path = "other.bin";
        bench.file = makeImage(0x2230U);
        bench.offsets.clear();
        /* The answer to the last request for the first file is already on the bus. */
        bench.requestUpdate(bench.path, 1U);
        bench.finish();
        CHECK(bench.infoRequests == 2);
    }
    CHECK(bench.updater.done());
    CHECK(installed(bench.file));
    CHECK(bench.responses.size() == 2U);
}

TEST_CASE("commands that are refused")
{
    Bench bench;
    bench.request(NEXUS_CAN_SERVICE_EXECUTE_COMMAND, {0xFF, 0xFF, 0}, 0U);
    bench.request(NEXUS_CAN_SERVICE_EXECUTE_COMMAND, {0xFD, 0xFF, 0}, 1U);
    bench.run(3);
    REQUIRE(bench.responses.size() == 2U);
    CHECK(bench.responses[0].payload == Vector{3, 0});
    CHECK(bench.responses[1].payload == Vector{4, 0});
    CHECK_FALSE(bench.updater.running());
}

TEST_CASE("the longest path")
{
    Bench bench;
    bench.path = std::string(255U, 'p');
    bench.download(makeImage(0x1000U));
    CHECK(bench.updater.done());
}

TEST_CASE("the registers")
{
    Bench bench(true);
    CHECK(bench.readRegister(NEXUS_CAN_REGISTER_VERSION_BOOTLOADER, 0U) == "FBL_Nexus_v1_00-01-00");
    CHECK(bench.readRegister(NEXUS_CAN_REGISTER_VERSION_APPLICATION, 1U) == "APP_Nexus_v1_07-08-09");

    bench.responses.clear();
    bench.request(NEXUS_CAN_SERVICE_REGISTER_ACCESS, {1, 'x', 0}, 2U);
    for (std::uint8_t index = 0U; index < 3U; ++index) {
        bench.request(NEXUS_CAN_SERVICE_REGISTER_LIST, {index, 0}, index);
    }
    bench.run(3);
    REQUIRE(bench.responses.size() == 4U);
    CHECK(bench.responses[0].payload == Vector(9U, 0U));  /* the empty value */
    const std::string first = NEXUS_CAN_REGISTER_VERSION_BOOTLOADER;
    CHECK(std::string(bench.responses[1].payload.begin() + 1, bench.responses[1].payload.end()) == first);
    CHECK(bench.responses[3].payload == Vector{0});

    Bench without;
    CHECK(without.readRegister(NEXUS_CAN_REGISTER_VERSION_APPLICATION, 0U).empty());
}

TEST_CASE("the node info")
{
    Bench bench(true);
    bench.request(NEXUS_CAN_SERVICE_NODE_GET_INFO, {});
    bench.run(3);
    REQUIRE(bench.responses.size() == 1U);
    const Vector& info = bench.responses[0].payload;
    CHECK(Vector(info.begin(), info.begin() + 6) == Vector{1, 0, 1, 0, 7, 8});
    CHECK(info.at(14) == 0xABU);
    CHECK(std::string(info.begin() + 31, info.begin() + 31 + info.at(30)) == NEXUS_CAN_NODE_NAME_RT);
}

TEST_CASE("frames for others and of other kinds are ignored")
{
    Bench bench;
    bench.send(cyphal::CanId{cyphal::Kind::request, 4U, NEXUS_CAN_SERVICE_NODE_GET_INFO, 20U, clientId}, 0U, {});
    bench.send(cyphal::CanId{cyphal::Kind::message, 4U, NEXUS_CAN_SUBJECT_HEARTBEAT, 0U, 20U}, 0U, {0, 0, 0, 0, 0, 0, 0});
    bench.request(500U, {});
    /* A block nobody asked for. */
    bench.send(cyphal::CanId{cyphal::Kind::response, 4U, NEXUS_CAN_SERVICE_FILE_READ, node::nodeId, clientId}, 0U,
               {0, 0, 1, 0, 9});
    bench.run(10);
    CHECK(bench.responses.empty());
    CHECK(FakeFlash::operations == 0);
}
