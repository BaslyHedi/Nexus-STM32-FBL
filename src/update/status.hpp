/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/update/status.hpp
 * @brief     The state of an update as the status code of the heartbeat.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-16
 *
 * The values are those of the CAN matrix. From firstFailure on, the update has failed.
 */

#ifndef NEXUS_SRC_UPDATE_STATUS_HPP
#define NEXUS_SRC_UPDATE_STATUS_HPP

#include <cstdint>

#include "nexus_can_matrix.h"

namespace nexus::fbl::update {

enum class Status : std::uint8_t {
    idle = NEXUS_CAN_STATUS_IDLE,
    erasing = NEXUS_CAN_STATUS_ERASING,
    receiving = NEXUS_CAN_STATUS_RECEIVING,
    checking = NEXUS_CAN_STATUS_CHECKING,
    crcError = NEXUS_CAN_STATUS_CRC_ERROR,
    imageTooLarge = NEXUS_CAN_STATUS_IMAGE_TOO_LARGE,
    transferTimeout = NEXUS_CAN_STATUS_TRANSFER_TIMEOUT,
    flashError = NEXUS_CAN_STATUS_FLASH_ERROR,
    fileError = NEXUS_CAN_STATUS_FILE_ERROR,
    sizeMismatch = NEXUS_CAN_STATUS_SIZE_MISMATCH
};

constexpr bool isFailure(Status status) noexcept
{
    return static_cast<std::uint8_t>(status) >= NEXUS_CAN_STATUS_FIRST_FAILURE;
}

}  /* namespace nexus::fbl::update */

#endif
