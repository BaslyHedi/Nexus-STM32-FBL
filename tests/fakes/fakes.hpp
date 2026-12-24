/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      tests/fakes/fakes.hpp
 * @brief     The hardware of src/port/port.hpp on the PC: flash, CRC and CAN.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-03
 *
 * The flash behaves as the real one where the logic depends on it: an operation takes a while, only
 * erased words may be written, and a second operation must not start before the first has ended. A
 * break of these rules is counted in violations, which each test expects to be 0.
 */

#ifndef NEXUS_TESTS_FAKES_FAKES_HPP
#define NEXUS_TESTS_FAKES_FAKES_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "nexus/cyphal/frame.hpp"
#include "nexus_stm32/memory_map.h"

namespace nexus::fbl::tests {

struct FakeFlash {
    static constexpr std::uint32_t size = 2U * NEXUS_FLASH_BANK_LENGTH;

    static inline std::vector<std::uint8_t> memory;
    static inline int busyPolls = 0;        /* how many busy() calls an operation lasts */
    static inline int left = 0;
    static inline int operations = 0;
    static inline int failAt = -1;          /* the operation that fails, counted from 0 */
    static inline bool lastFailed = false;
    static inline int violations = 0;
    static inline std::uint32_t tornWord = 0U;  /* an address whose read reports an ECC error */
    static inline bool readError = false;

    static void reset()
    {
        memory.assign(size, 0xFFU);
        busyPolls = 2;
        left = 0;
        operations = 0;
        failAt = -1;
        lastFailed = false;
        violations = 0;
        tornWord = 0U;
        readError = false;
    }

    static void begin()
    {
        violations += (left != 0) ? 1 : 0;
        lastFailed = operations == failAt;
        ++operations;
        left = busyPolls;
    }

    static void startErase(std::uint32_t address)
    {
        begin();
        const std::uint32_t sector = (address - NEXUS_FLASH_ORIGIN) & ~(std::uint32_t{NEXUS_FLASH_SECTOR_LENGTH} - 1U);
        violations += (address < NEXUS_APP_FLASH_ORIGIN) ? 1 : 0;
        for (std::uint32_t i = 0U; i < NEXUS_FLASH_SECTOR_LENGTH; ++i) {
            memory.at(sector + i) = 0xFFU;
        }
    }

    static void startWrite(std::uint32_t address, const std::uint8_t* bytes)
    {
        begin();
        violations += ((address % NEXUS_FLASH_WRITE_LENGTH) != 0U) ? 1 : 0;
        violations += (address < NEXUS_APP_FLASH_ORIGIN) ? 1 : 0;
        for (std::uint32_t i = 0U; i < NEXUS_FLASH_WRITE_LENGTH; ++i) {
            std::uint8_t& cell = memory.at(address - NEXUS_FLASH_ORIGIN + i);
            violations += (cell != 0xFFU) ? 1 : 0;
            cell = bytes[i];
        }
    }

    static bool busy()
    {
        const bool running = left > 0;
        left -= running ? 1 : 0;
        return running;
    }

    static bool failed() { return lastFailed; }

    static std::uint32_t read(std::uint32_t address)
    {
        readError = readError || (address == tornWord);
        const std::size_t at = address - NEXUS_FLASH_ORIGIN;
        return static_cast<std::uint32_t>(memory.at(at)) | (static_cast<std::uint32_t>(memory.at(at + 1U)) << 8U) |
               (static_cast<std::uint32_t>(memory.at(at + 2U)) << 16U) |
               (static_cast<std::uint32_t>(memory.at(at + 3U)) << 24U);
    }

    static bool takeReadError()
    {
        const bool error = readError;
        readError = false;
        return error;
    }
};

/* The CRC-32 of zlib, bit by bit. */
struct FakeCrc {
    static inline std::uint32_t state = 0U;

    static void start() { state = 0xFFFFFFFFU; }
    static void add(std::uint32_t word)
    {
        state ^= word;
        for (int bit = 0; bit < 32; ++bit) {
            state = ((state & 1U) != 0U) ? ((state >> 1U) ^ 0xEDB88320U) : (state >> 1U);
        }
    }
    static std::uint32_t value() { return ~state; }
};

struct FakeCan {
    static inline std::deque<cyphal::Frame> toNode;
    static inline std::vector<cyphal::Frame> fromNode;
    static inline bool connected = true;
    static inline int held = 0;  /* frames the controller cannot send while the cable is off */
    static inline int cancels = 0;

    static void reset()
    {
        toNode.clear();
        fromNode.clear();
        connected = true;
        held = 0;
        cancels = 0;
    }

    static bool transmit(std::uint32_t id, const std::uint8_t* data, std::size_t size)
    {
        bool taken = connected;
        if (connected) {
            cyphal::Frame frame;
            frame.id = id;
            frame.size = static_cast<std::uint8_t>(size);
            for (std::size_t i = 0U; i < size; ++i) {
                frame.data[i] = data[i];
            }
            fromNode.push_back(frame);
        } else if (held < 3) {
            ++held;
            taken = true;
        }
        return taken;
    }

    static bool receive(std::uint32_t& id, std::uint8_t* data, std::size_t& size)
    {
        const bool waiting = !toNode.empty();
        if (waiting) {
            const cyphal::Frame frame = toNode.front();
            toNode.pop_front();
            id = frame.id;
            size = frame.size;
            for (std::size_t i = 0U; i < size; ++i) {
                data[i] = frame.data[i];
            }
        }
        return waiting;
    }

    static void cancel()
    {
        held = 0;
        ++cancels;
    }
};

}  /* namespace nexus::fbl::tests */

#endif
