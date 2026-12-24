# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      cmake/can-matrix.cmake
# Brief:     Generates nexus_can_matrix.h from the pinned CAN matrix, as the target nexus_can_matrix.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-14, SW-20
#
# Used by the image and by the host tests. The generator of third_party/nexus_can_utils checks the
# matrix, and fails when its version is not NEXUS_CAN_MATRIX_VERSION. It needs Python with PyYAML.

get_filename_component(_can_utils "${CMAKE_CURRENT_LIST_DIR}/../third_party/nexus_can_utils" ABSOLUTE)
if(NOT EXISTS "${_can_utils}/generator/generate.py")
  message(FATAL_ERROR "Nexus-CAN-Utils is missing. Run: git submodule update --init")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_can_matrix_dir "${CMAKE_BINARY_DIR}/generated/can")
execute_process(
  COMMAND ${Python3_EXECUTABLE} "${_can_utils}/generator/generate.py"
    --tag "v${NEXUS_CAN_MATRIX_VERSION}" --header "${_can_matrix_dir}/nexus_can_matrix.h"
  RESULT_VARIABLE _result)
if(NOT _result EQUAL 0)
  message(FATAL_ERROR "the CAN matrix was not generated (PyYAML installed? submodule at v${NEXUS_CAN_MATRIX_VERSION}?)")
endif()
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${_can_utils}/matrix/nexus.yaml" "${_can_utils}/generator/generate.py")

add_library(nexus_can_matrix INTERFACE)
target_include_directories(nexus_can_matrix INTERFACE "${_can_matrix_dir}")
