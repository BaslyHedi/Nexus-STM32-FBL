/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      cyphal/include/nexus/cyphal/serialization.hpp
 * @brief     Writes and reads the fields of a Cyphal data type, little-endian.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-02, SW-03
 *
 * Cyphal Specification v1.0, section 3.7. Only byte-aligned fields: the types of the FBL have no
 * others, once the flags of a byte are put together by the type itself.
 *
 * A reader past the end of the data gets zeros, the implicit zero extension of the specification.
 */

#ifndef NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_SERIALIZATION_HPP
#define NEXUS_CYPHAL_INCLUDE_NEXUS_CYPHAL_SERIALIZATION_HPP

#include <cstddef>
#include <cstdint>

namespace nexus::cyphal {

/* Bytes that belong to someone else. */
struct Bytes {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0U;
};

constexpr bool equal(const Bytes& a, const Bytes& b) noexcept
{
    bool same = a.size == b.size;
    for (std::size_t index = 0U; same && (index < a.size); ++index) {
        same = a.data[index] == b.data[index];
    }
    return same;
}

/* The buffer of one serialized object. What does not fit is dropped. */
template <std::size_t Capacity>
class Writer {
public:
    /* An unsigned integer of count bytes, 1 to 8. */
    constexpr void integer(std::uint64_t value, std::size_t count) noexcept
    {
        for (std::size_t index = 0U; index < count; ++index) {
            byte(static_cast<std::uint8_t>((value >> (8U * index)) & 0xFFU));
        }
    }

    constexpr void byte(std::uint8_t value) noexcept
    {
        if (size_ < Capacity) {
            buffer_[size_] = value;
            ++size_;
        }
    }

    constexpr void bytes(const Bytes& source) noexcept
    {
        for (std::size_t index = 0U; index < source.size; ++index) {
            byte(source.data[index]);
        }
    }

    constexpr const std::uint8_t* data() const noexcept { return buffer_; }
    constexpr std::size_t size() const noexcept { return size_; }

private:
    std::uint8_t buffer_[Capacity] = {};
    std::size_t size_ = 0U;
};

class Reader {
public:
    constexpr Reader(const std::uint8_t* data, std::size_t size) noexcept : data_(data), size_(size) {}

    /* An unsigned integer of count bytes, 1 to 8. */
    constexpr std::uint64_t integer(std::size_t count) noexcept
    {
        std::uint64_t value = 0U;
        for (std::size_t index = 0U; index < count; ++index) {
            if (offset_ < size_) {
                value |= static_cast<std::uint64_t>(data_[offset_]) << (8U * index);
                ++offset_;
            }
        }
        return value;
    }

    /* The next count bytes. Fewer when the data ends before. */
    constexpr Bytes bytes(std::size_t count) noexcept
    {
        const std::size_t left = size_ - offset_;
        const Bytes view{data_ + offset_, (count < left) ? count : left};
        offset_ += view.size;
        return view;
    }

    constexpr std::size_t left() const noexcept { return size_ - offset_; }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t offset_ = 0U;
};

}  /* namespace nexus::cyphal */

#endif
