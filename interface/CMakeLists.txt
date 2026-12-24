# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      interface/CMakeLists.txt
# Brief:     The headers shared with the application, as the target nexus_interface.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-12

add_library(nexus_interface INTERFACE)
target_include_directories(nexus_interface INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
