# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      third_party/CMakeLists.txt
# Brief:     CMSIS, used header-only, and the CAN matrix header.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-14, SW-20
#
# SYSTEM include paths: warnings inside ST and Arm headers are not ours. system_stm32h5xx.c and ST's
# startup file are not compiled (drivers/startup/README.md).

set(_core_include   ${CMAKE_CURRENT_SOURCE_DIR}/cmsis_core/Include)
set(_device_include ${CMAKE_CURRENT_SOURCE_DIR}/cmsis_device_h5/Include)

if(NOT EXISTS ${_device_include}/stm32h533xx.h OR NOT EXISTS ${_core_include}/core_cm33.h)
  message(FATAL_ERROR "CMSIS is missing. Run: git submodule update --init")
endif()

add_library(nexus_cmsis INTERFACE)
target_include_directories(nexus_cmsis SYSTEM INTERFACE ${_core_include} ${_device_include})
target_compile_definitions(nexus_cmsis INTERFACE STM32H533xx)

include(${CMAKE_SOURCE_DIR}/cmake/can-matrix.cmake)
