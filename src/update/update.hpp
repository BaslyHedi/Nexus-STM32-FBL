/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/update/update.hpp
 * @brief     The update state machine: size, erase, receive and program, check.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-09, SW-16, SW-17, SW-18
 *
 * It knows neither the bus nor the registers. It says what it wants next, the size of the file or
 * a block of it, and is told the answer. Who asks, how often and how long is the business of the
 * caller (src/node/file_client.hpp).
 *
 *   sizing     wants the size. An answer that cannot be used ends here: nothing is erased yet
 *   erasing    the whole application region, sector by sector
 *   receiving  wants a block, programs it, wants the next. A block below 256 bytes is the last
 *   checking   the image as it is in the flash (src/image/image.hpp)
 *   done       the caller starts the application
 *   failed     the reason stays in status() until the next start()
 *
 * step() never waits: it starts at most one flash operation, or checks a few words, and returns.
 */

#ifndef NEXUS_SRC_UPDATE_UPDATE_HPP
#define NEXUS_SRC_UPDATE_UPDATE_HPP

#include <cstddef>
#include <cstdint>

#include "image/image.hpp"
#include "nexus_stm32/memory_map.h"
#include "port/port.hpp"
#include "update/status.hpp"

namespace nexus::fbl::update {

/* The size of a full block, fixed by uavcan.file.Read. */
inline constexpr std::size_t blockSize = 256U;

enum class Want : std::uint8_t { nothing, size, block };

template <class Flash, class Crc>
class Update {
    static_assert(port::isFlash<Flash>, "Update: Flash does not meet src/port/port.hpp");
    static_assert(port::isCrc<Crc>, "Update: Crc does not meet src/port/port.hpp");

public:
    /* Starts an update, also in the middle of another one. */
    void start() noexcept
    {
        state_ = State::sizing;
        status_ = Status::idle;
        size_ = 0U;
        received_ = 0U;
        erased_ = 0U;
        blockLength_ = 0U;
        written_ = 0U;
        waiting_ = true;
    }

    /* What the update needs from the file server now. The answer comes with one of the three
     * functions below it. */
    Want want() const noexcept
    {
        Want wanted = Want::nothing;
        if (waiting_) {
            wanted = (state_ == State::sizing) ? Want::size : Want::block;
        }
        return wanted;
    }

    /* Where the wanted block starts in the file. */
    std::uint32_t offset() const noexcept { return received_; }

    /* The size of the file. usable is false for an error, or for something that is not a file. */
    void sizeReceived(bool usable, std::uint64_t size) noexcept
    {
        if (want() == Want::size) {
            if (!usable || (size == 0U)) {
                fail(Status::fileError);
            } else if (size > regionLength) {
                fail(Status::imageTooLarge);
            } else {
                size_ = static_cast<std::uint32_t>(size);
                waiting_ = false;
                state_ = State::erasing;
                status_ = Status::erasing;
            }
        }
    }

    /* The block at offset(). It is copied. */
    void blockReceived(bool usable, const std::uint8_t* data, std::size_t length) noexcept
    {
        if (want() == Want::block) {
            const bool last = length < blockSize;
            const std::uint32_t end = received_ + static_cast<std::uint32_t>(length);
            if (!usable || (length > blockSize)) {
                fail(Status::fileError);
            } else if ((end > size_) || (last && (end != size_))) {
                fail(Status::sizeMismatch);
            } else {
                for (std::size_t index = 0U; index < paddedBlock; ++index) {
                    /* The erased state after the end, for a last write that is not full. */
                    block_[index] = (index < length) ? data[index] : std::uint8_t{0xFFU};
                }
                blockLength_ = length;
                lastBlock_ = last;
                written_ = 0U;
                waiting_ = false;
            }
        }
    }

    /* The file server does not answer any more. */
    void serverLost() noexcept
    {
        if (waiting_) {
            fail(Status::transferTimeout);
        }
    }

    /* Advances the flash work. Called on each pass of the main loop. */
    void step() noexcept
    {
        if (state_ == State::erasing) {
            erase();
        } else if ((state_ == State::receiving) && !waiting_) {
            program();
        } else if (state_ == State::checking) {
            if (!check_.step()) {
                if (check_.valid()) {
                    state_ = State::done;
                } else {
                    fail(Status::crcError);
                }
            }
        } else {
            /* Waiting for the server, or nothing to do. */
        }
    }

    Status status() const noexcept { return status_; }
    bool running() const noexcept
    {
        return (state_ != State::idle) && (state_ != State::failed) && (state_ != State::done);
    }
    bool done() const noexcept { return state_ == State::done; }
    /* True from the first erase on: the image that was in the region is gone. */
    bool regionTouched() const noexcept { return touched_; }

    /* The progress, for the LEDs. A size of 0 is not known yet. */
    std::uint32_t received() const noexcept { return received_; }
    std::uint32_t size() const noexcept { return size_; }

private:
    enum class State : std::uint8_t { idle, sizing, erasing, receiving, checking, done, failed };

    static constexpr std::uint32_t regionStart = NEXUS_APP_FLASH_ORIGIN;
    static constexpr std::uint32_t regionLength = NEXUS_APP_FLASH_LENGTH;
    static constexpr std::uint32_t sectorLength = NEXUS_FLASH_SECTOR_LENGTH;
    static constexpr std::size_t writeLength = NEXUS_FLASH_WRITE_LENGTH;
    static constexpr std::size_t paddedBlock = blockSize;
    static_assert((blockSize % writeLength) == 0U, "update: a block is a whole number of flash writes");
    static_assert((regionLength % sectorLength) == 0U, "update: the region is a whole number of sectors");

    void fail(Status reason) noexcept
    {
        state_ = State::failed;
        status_ = reason;
        waiting_ = false;
    }

    /* A flash operation that an earlier update started may still run: it ends first, and its
     * result does not count (erased_ is 0 then). */
    void erase() noexcept
    {
        if (!Flash::busy()) {
            if ((erased_ != 0U) && Flash::failed()) {
                fail(Status::flashError);
            } else if (erased_ == regionLength) {
                state_ = State::receiving;
                status_ = Status::receiving;
                waiting_ = true;
            } else {
                touched_ = true;
                Flash::startErase(regionStart + erased_);
                erased_ += sectorLength;
            }
        }
    }

    void program() noexcept
    {
        if (!Flash::busy()) {
            if ((written_ != 0U) && Flash::failed()) {
                fail(Status::flashError);
            } else if (written_ < blockLength_) {
                Flash::startWrite(regionStart + received_ + static_cast<std::uint32_t>(written_),
                                  &block_[written_]);
                written_ += writeLength;
            } else {
                received_ += static_cast<std::uint32_t>(blockLength_);
                if (lastBlock_) {
                    state_ = State::checking;
                    status_ = Status::checking;
                    check_.start(regionStart, received_);
                } else {
                    waiting_ = true;
                }
            }
        }
    }

    image::Check<Flash, Crc> check_ = {};
    std::uint8_t block_[paddedBlock] = {};
    std::size_t blockLength_ = 0U;
    std::size_t written_ = 0U;
    std::uint32_t size_ = 0U;
    std::uint32_t received_ = 0U;
    std::uint32_t erased_ = 0U;
    State state_ = State::idle;
    Status status_ = Status::idle;
    bool waiting_ = false;
    bool lastBlock_ = false;
    bool touched_ = false;
};

}  /* namespace nexus::fbl::update */

#endif
