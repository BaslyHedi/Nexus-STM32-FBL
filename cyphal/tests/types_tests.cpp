/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/tests/types_tests.cpp
 * @brief     Host tests of the data types against their layout in the specification.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02
 */

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "nexus/cyphal/types/execute_command.hpp"
#include "nexus/cyphal/types/file.hpp"
#include "nexus/cyphal/types/node.hpp"
#include "nexus/cyphal/types/registers.hpp"

using namespace nexus::cyphal;
using Vector = std::vector<std::uint8_t>;

namespace {

template <class Writer>
Vector bytesOf(const Writer& out)
{
    return Vector(out.data(), out.data() + out.size());
}

Bytes view(const Vector& data) { return Bytes{data.data(), data.size()}; }
Vector text(const std::string& s) { return Vector(s.begin(), s.end()); }

}  /* namespace */

TEST_CASE("heartbeat: the example of the specification, section 4.2.3")
{
    node::Heartbeat beat;
    beat.uptimeS = 3U;
    beat.mode = node::Mode::initialization;
    beat.statusCode = 0xA1U;
    CHECK(bytesOf(node::serialize(beat)) == Vector{3, 0, 0, 0, 0, 1, 0xA1});
}

TEST_CASE("node info: 33 bytes without a name, the name after the 30 fixed bytes")
{
    node::Info info;
    info.software = node::Version{2U, 7U};
    info.uniqueId[0] = 0x55U;
    CHECK(bytesOf(node::serialize(info)).size() == 33U);

    const Vector name = text("nexus.rt");
    info.name = view(name);
    const Vector out = bytesOf(node::serialize(info));
    CHECK(out.size() == 41U);
    CHECK(Vector(out.begin(), out.begin() + 6) == Vector{1, 0, 0, 0, 2, 7});
    CHECK(out[14] == 0x55U);
    CHECK(out[30] == 8U);
    CHECK(Vector(out.begin() + 31, out.begin() + 39) == name);
}

TEST_CASE("execute command")
{
    Vector request{0xFD, 0xFF, 7};
    const Vector path = text("app.bin");
    request.insert(request.end(), path.begin(), path.end());
    const command::Request read = command::deserialize(view(request));
    CHECK(read.command == command::beginSoftwareUpdate);
    CHECK(equal(read.parameter, view(path)));

    CHECK(bytesOf(command::serialize(command::Status::badState)) == Vector{5, 0});

    /* Cut short: the parameter is what is there, never more. */
    CHECK(command::deserialize(view(Vector{0xFD, 0xFF, 200, 'a'})).parameter.size == 1U);
    CHECK(command::deserialize(view(Vector{})).parameter.size == 0U);
}

TEST_CASE("file info")
{
    const Vector path = text("a/b");
    CHECK(bytesOf(file::serializeInfoRequest(view(path))) == Vector{3, 'a', '/', 'b'});

    const file::InfoResponse info =
        file::deserializeInfoResponse(view(Vector{0, 0, 0x90, 0x59, 0x01, 0, 0, 1, 2, 3, 4, 5, 0x05}));
    CHECK(info.error == file::errorOk);
    CHECK(info.size == 0x15990U);
    CHECK(info.isFile);
    CHECK(info.isReadable);
    CHECK(file::deserializeInfoResponse(view(Vector{2, 0})).error == 2U);
    CHECK(file::deserializeInfoResponse(view(Vector{0, 0, 0, 0, 0, 0, 1})).size == 0x100000000ULL);
}

TEST_CASE("file read")
{
    const Vector path = text("f");
    CHECK(bytesOf(file::serializeReadRequest(0x12345U, view(path))) == Vector{0x45, 0x23, 0x01, 0, 0, 1, 'f'});

    const Vector response{0, 0, 3, 0, 7, 8, 9};
    const file::ReadResponse read = file::deserializeReadResponse(view(response));
    CHECK(read.wellFormed);
    CHECK(read.data.size == 3U);
    CHECK(read.data.data[2] == 9U);
    CHECK_FALSE(file::deserializeReadResponse(view(Vector{0, 0, 4, 0, 7, 8, 9})).wellFormed);
    CHECK_FALSE(file::deserializeReadResponse(view(Vector{0, 0, 1, 1})).wellFormed);
}

TEST_CASE("registers")
{
    const Vector name = text("nexus.x");
    Vector request{7};
    request.insert(request.end(), name.begin(), name.end());
    request.push_back(0U);  /* the empty value: read only */
    CHECK(equal(registers::deserializeAccessRequest(view(request)), view(name)));

    const Vector value = text("AB");
    CHECK(bytesOf(registers::serializeText(view(value))) == Vector{0, 0, 0, 0, 0, 0, 0, 2, 1, 2, 0, 'A', 'B'});
    CHECK(bytesOf(registers::serializeText(Bytes{})) == Vector{0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0});
    CHECK(bytesOf(registers::serializeMissing()) == Vector{0, 0, 0, 0, 0, 0, 0, 0, 0});

    CHECK(registers::deserializeListRequest(view(Vector{1, 2})) == 0x201U);
    CHECK(bytesOf(registers::serializeListResponse(view(value))) == Vector{2, 'A', 'B'});
    CHECK(bytesOf(registers::serializeListResponse(Bytes{})) == Vector{0});
}
