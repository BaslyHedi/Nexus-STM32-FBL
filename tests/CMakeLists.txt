# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      tests/CMakeLists.txt
# Brief:     The host tests: a project of its own, built with the compiler of the PC.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-21
#
# Not part of the image: the root project only knows the cross compiler. From the repository root:
#   cmake -S tests -B build/host -G Ninja && cmake --build build/host && ctest --test-dir build/host

cmake_minimum_required(VERSION 3.25)
include(${CMAKE_CURRENT_LIST_DIR}/../cmake/project-settings.cmake)
project(Nexus-STM32-FBL-Tests LANGUAGES CXX)

set(_root ${CMAKE_CURRENT_LIST_DIR}/..)
if(NOT EXISTS ${_root}/third_party/doctest/doctest/doctest.h)
  message(FATAL_ERROR "doctest is missing. Run: git submodule update --init")
endif()
include(${_root}/cmake/can-matrix.cmake)

# The tests. One source per line: a new test file adds one line here.
add_executable(fbl_tests
  main.cpp
  image_tests.cpp
  display_tests.cpp
  node_tests.cpp
  ${_root}/src/leds/player.cpp
  ${_root}/cyphal/tests/transfer_crc_checks.cpp
  ${_root}/cyphal/tests/transport_tests.cpp
  ${_root}/cyphal/tests/types_tests.cpp)

target_compile_features(fbl_tests PRIVATE cxx_std_17)
target_include_directories(fbl_tests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR} ${_root}/src ${_root}/cyphal/include ${_root}/interface/include)
target_include_directories(fbl_tests SYSTEM PRIVATE ${_root}/third_party/doctest)
target_link_libraries(fbl_tests PRIVATE nexus_can_matrix)
# The address and undefined behaviour sanitizers: what the target would do silently fails here.
target_compile_options(fbl_tests PRIVATE -g -Wall -Wextra -Wconversion -Wshadow -Werror
  -fsanitize=address,undefined -fno-sanitize-recover=all)
target_link_options(fbl_tests PRIVATE -fsanitize=address,undefined)

enable_testing()
add_test(NAME fbl_tests COMMAND fbl_tests)
add_test(NAME image_tool COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${_root}/tools/tests)
