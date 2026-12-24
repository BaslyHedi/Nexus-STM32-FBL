# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      cmake/nexus-common.cmake
# Brief:     What the pinned Nexus-Common gives: nexus_cyphal, nexus_stm32 and nexus_can_matrix.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-14, SW-20, SW-22
#
# Used by the image and by the host tests. nexus_cyphal is the Cyphal stack, nexus_stm32 the contract
# with the application. nexus_can_matrix has nexus_can_matrix.h, generated here: the generator checks
# the matrix, and fails when the version of Nexus-Common is not NEXUS_COMMON_VERSION. It needs Python
# with PyYAML.

get_filename_component(NEXUS_COMMON_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/nexus_common" ABSOLUTE)
if(NOT EXISTS "${NEXUS_COMMON_DIR}/stm32/CMakeLists.txt")
  message(FATAL_ERROR "Nexus-Common is missing or too old. Run: git submodule update --init")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_can_matrix_dir "${CMAKE_BINARY_DIR}/generated/can")
execute_process(
  COMMAND ${Python3_EXECUTABLE} "${NEXUS_COMMON_DIR}/generator/generate.py"
    --tag "v${NEXUS_COMMON_VERSION}" --header "${_can_matrix_dir}/nexus_can_matrix.h"
  RESULT_VARIABLE _result)
if(NOT _result EQUAL 0)
  message(FATAL_ERROR "the CAN matrix was not generated (PyYAML installed? submodule at v${NEXUS_COMMON_VERSION}?)")
endif()
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${NEXUS_COMMON_DIR}/matrix/nexus.yaml" "${NEXUS_COMMON_DIR}/generator/generate.py")

add_library(nexus_can_matrix INTERFACE)
target_include_directories(nexus_can_matrix INTERFACE "${_can_matrix_dir}")

add_subdirectory("${NEXUS_COMMON_DIR}/cyphal" "${CMAKE_BINARY_DIR}/nexus_common/cyphal")
add_subdirectory("${NEXUS_COMMON_DIR}/stm32" "${CMAKE_BINARY_DIR}/nexus_common/stm32")
