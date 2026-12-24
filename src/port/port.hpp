/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/port/port.hpp
 * @brief     What the logic needs from the hardware, as requirements on a type, checked at compile time.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-03
 *
 * C++17 has no concepts. Each requirement below is a constant that is true when a type has the
 * functions it names, with their types. The templates of src/ assert it, so a driver or a fake that
 * does not fit is refused with one line. All functions are static: the hardware exists once.
 *
 * Can, classic CAN with 29-bit identifiers:
 *   bool transmit(id, data, size)     hands a frame to the controller; false when it has no room
 *   bool receive(id, data, size)      the next frame received, up to 8 bytes; false when none waits
 *   void cancel()                     gives up the frames the controller could not send
 *
 * Flash, one operation at a time. Addresses are absolute:
 *   void startErase(address)          starts to erase the sector that holds the address
 *   void startWrite(address, bytes)   starts to write NEXUS_FLASH_WRITE_LENGTH bytes
 *   bool busy()                       an operation runs
 *   bool failed()                     the last operation ended with an error; valid once not busy
 *   uint32_t read(address)            the 32-bit word at an address
 *   bool takeReadError()              a word read since the last call could not be corrected
 *
 * Crc, the CRC-32 of zlib over 32-bit words taken as four bytes, the lowest first:
 *   void start(), void add(word), uint32_t value()
 */

#ifndef NEXUS_SRC_PORT_PORT_HPP
#define NEXUS_SRC_PORT_PORT_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace nexus::fbl::port {

namespace detail {

template <class T, class = void>
struct IsCan : std::false_type {};
template <class T>
struct IsCan<T, std::enable_if_t<
                    std::is_same_v<bool, decltype(T::transmit(std::uint32_t{}, std::declval<const std::uint8_t*>(),
                                                              std::size_t{}))> &&
                    std::is_same_v<bool, decltype(T::receive(std::declval<std::uint32_t&>(),
                                                             std::declval<std::uint8_t*>(),
                                                             std::declval<std::size_t&>()))> &&
                    std::is_same_v<void, decltype(T::cancel())>>> : std::true_type {};

template <class T, class = void>
struct IsFlash : std::false_type {};
template <class T>
struct IsFlash<T, std::enable_if_t<
                      std::is_same_v<void, decltype(T::startErase(std::uint32_t{}))> &&
                      std::is_same_v<void, decltype(T::startWrite(std::uint32_t{},
                                                                  std::declval<const std::uint8_t*>()))> &&
                      std::is_same_v<bool, decltype(T::busy())> && std::is_same_v<bool, decltype(T::failed())> &&
                      std::is_same_v<std::uint32_t, decltype(T::read(std::uint32_t{}))> &&
                      std::is_same_v<bool, decltype(T::takeReadError())>>> : std::true_type {};

template <class T, class = void>
struct IsCrc : std::false_type {};
template <class T>
struct IsCrc<T, std::enable_if_t<std::is_same_v<void, decltype(T::start())> &&
                                 std::is_same_v<void, decltype(T::add(std::uint32_t{}))> &&
                                 std::is_same_v<std::uint32_t, decltype(T::value())>>> : std::true_type {};

}  /* namespace detail */

template <class T>
inline constexpr bool isCan = detail::IsCan<T>::value;
template <class T>
inline constexpr bool isFlash = detail::IsFlash<T>::value;
template <class T>
inline constexpr bool isCrc = detail::IsCrc<T>::value;

}  /* namespace nexus::fbl::port */

#endif
