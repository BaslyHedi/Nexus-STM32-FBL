/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/fdcan/fdcan.cpp
 * @brief     FDCAN2 on PB12 and PB13: classic CAN, 29-bit identifiers, polled.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22, SW-14, SW-19
 *
 * RM0481 Rev 5, section 60. The bit timing comes from the CAN matrix, whose prescaler is for the
 * 24 MHz crystal; the registers take each value minus 1. The message RAM has a fixed layout
 * (figure 875), and that of FDCAN2 follows that of FDCAN1.
 */

#include "stm32h533/fdcan/fdcan.hpp"

#include "nexus_can_matrix.h"
#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

namespace {

static_assert(NEXUS_CAN_CLOCK_RT == 24000000U, "fdcan: the matrix has the prescaler for the 24 MHz crystal");
static_assert((NEXUS_CAN_CLOCK_RT / (NEXUS_CAN_PRESCALER_RT * NEXUS_CAN_BIT_QUANTA)) == NEXUS_CAN_BITRATE,
              "fdcan: the prescaler and the quanta give the bit rate");
static_assert((1U + NEXUS_CAN_BIT_PROP_SEG + NEXUS_CAN_BIT_PHASE_SEG1 + NEXUS_CAN_BIT_PHASE_SEG2) ==
                  NEXUS_CAN_BIT_QUANTA,
              "fdcan: the segments make the bit");

/* PB12 is FDCAN2_RX and PB13 is FDCAN2_TX on alternate function 9 (DS14539, HW-22). */
constexpr std::uint32_t canAlternateFunction = 9U;

/* The message RAM of FDCAN2, in bytes from the start of the shared RAM. */
constexpr std::uint32_t instanceOffset = 0x350U;
constexpr std::uint32_t instanceSize = 0x350U;
constexpr std::uint32_t extendedFilterOffset = 0x70U;
constexpr std::uint32_t rxFifo0Offset = 0xB0U;
constexpr std::uint32_t txBufferOffset = 0x278U;
constexpr std::uint32_t elementSize = 72U;

/* Word 0 of an element: the identifier, and the flags of a 29-bit one and of a remote frame. */
constexpr std::uint32_t elementIdMask = 0x1FFFFFFFU;
constexpr std::uint32_t elementExtended = 1UL << 30U;
constexpr std::uint32_t elementRemote = 1UL << 29U;
/* Word 1: the data length code. */
constexpr std::uint32_t elementDlcPos = 16U;
constexpr std::uint32_t elementDlcMask = 0xFU;
constexpr std::uint32_t largestSize = 8U;

/* Word 0 of a filter: 001 stores into Rx FIFO 0. Word 1: 10 is identifier and mask. */
constexpr std::uint32_t filterToFifo0 = 1UL << 29U;
constexpr std::uint32_t filterIdAndMask = 2UL << 30U;

/* RXGFC.ANFE and ANFS: 10 refuses the frames that match no filter. */
constexpr std::uint32_t refuseUnmatched = 2U;

constexpr std::uint32_t allTxBuffers = 7U;

volatile std::uint32_t& messageRam(std::uint32_t offset)
{
    return *reinterpret_cast<volatile std::uint32_t*>(SRAMCAN_BASE + instanceOffset + offset);
}

void initPins()
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    static_cast<void>(RCC->AHB2ENR);

    GPIOB->AFR[1] = (GPIOB->AFR[1] & ~(GPIO_AFRH_AFSEL12_Msk | GPIO_AFRH_AFSEL13_Msk)) |
                    (canAlternateFunction << GPIO_AFRH_AFSEL12_Pos) |
                    (canAlternateFunction << GPIO_AFRH_AFSEL13_Pos);
    /* A pull-up on RX: without a transceiver the bus reads recessive. */
    GPIOB->PUPDR = (GPIOB->PUPDR & ~(GPIO_PUPDR_PUPD12_Msk | GPIO_PUPDR_PUPD13_Msk)) | GPIO_PUPDR_PUPD12_0;
    GPIOB->OSPEEDR = (GPIOB->OSPEEDR & ~GPIO_OSPEEDR_OSPEED13_Msk) | GPIO_OSPEEDR_OSPEED13_0;
    /* MODER 10: alternate function. Last, so TX comes up recessive from the controller. */
    GPIOB->MODER = (GPIOB->MODER & ~(GPIO_MODER_MODE12_Msk | GPIO_MODER_MODE13_Msk)) |
                   GPIO_MODER_MODE12_1 | GPIO_MODER_MODE13_1;
}

}  /* namespace */

void Fdcan::init(std::uint32_t filterId, std::uint32_t filterMask)
{
    /* FDCANSEL 00: the crystal, hse_ck. It is the reset value, written to be sure of it. */
    RCC->CCIPR5 &= ~RCC_CCIPR5_FDCANSEL_Msk;
    RCC->APB1HENR |= RCC_APB1HENR_FDCANEN;
    static_cast<void>(RCC->APB1HENR);

    /* The registers are open while INIT and CCE are set. Each flag crosses into the kernel clock
     * domain, so it is read back before the next step. */
    FDCAN2->CCCR &= ~FDCAN_CCCR_CSR_Msk;
    while ((FDCAN2->CCCR & FDCAN_CCCR_CSA_Msk) != 0U) {
    }
    FDCAN2->CCCR |= FDCAN_CCCR_INIT_Msk;
    while ((FDCAN2->CCCR & FDCAN_CCCR_INIT_Msk) == 0U) {
    }
    FDCAN2->CCCR |= FDCAN_CCCR_CCE_Msk;

    /* Classic CAN, with the automatic retransmission that is on by default. */
    FDCAN2->CCCR &= ~(FDCAN_CCCR_FDOE_Msk | FDCAN_CCCR_BRSE_Msk | FDCAN_CCCR_DAR_Msk |
                      FDCAN_CCCR_MON_Msk | FDCAN_CCCR_ASM_Msk | FDCAN_CCCR_TEST_Msk);

    /* NTSEG1 is the propagation segment and phase segment 1 together. */
    FDCAN2->NBTP = ((NEXUS_CAN_BIT_SJW - 1U) << FDCAN_NBTP_NSJW_Pos) |
                   ((NEXUS_CAN_PRESCALER_RT - 1U) << FDCAN_NBTP_NBRP_Pos) |
                   ((NEXUS_CAN_BIT_PROP_SEG + NEXUS_CAN_BIT_PHASE_SEG1 - 1U) << FDCAN_NBTP_NTSEG1_Pos) |
                   ((NEXUS_CAN_BIT_PHASE_SEG2 - 1U) << FDCAN_NBTP_NTSEG2_Pos);

    /* The message RAM holds noise after a power-on. */
    for (std::uint32_t offset = 0U; offset < instanceSize; offset += 4U) {
        messageRam(offset) = 0U;
    }
    messageRam(extendedFilterOffset) = filterToFifo0 | (filterId & elementIdMask);
    messageRam(extendedFilterOffset + 4U) = filterIdAndMask | (filterMask & elementIdMask);

    /* One 29-bit filter; 11-bit, remote and other frames are refused. The FIFO blocks when full. */
    FDCAN2->RXGFC = (1U << FDCAN_RXGFC_LSE_Pos) | (refuseUnmatched << FDCAN_RXGFC_ANFE_Pos) |
                    (refuseUnmatched << FDCAN_RXGFC_ANFS_Pos) | FDCAN_RXGFC_RRFE_Msk | FDCAN_RXGFC_RRFS_Msk;
    /* The three transmit buffers as a FIFO: the frames of a transfer have to stay in order. */
    FDCAN2->TXBC = 0U;

    initPins();
    FDCAN2->CCCR &= ~FDCAN_CCCR_INIT_Msk;
}

bool Fdcan::transmit(std::uint32_t id, const std::uint8_t* data, std::size_t size)
{
    const std::uint32_t status = FDCAN2->TXFQS;
    const bool room = ((status & FDCAN_TXFQS_TFQF_Msk) == 0U) && (size <= largestSize);
    if (room) {
        const std::uint32_t index = (status & FDCAN_TXFQS_TFQPI_Msk) >> FDCAN_TXFQS_TFQPI_Pos;
        const std::uint32_t element = txBufferOffset + (index * elementSize);
        std::uint32_t words[2] = {0U, 0U};
        for (std::size_t byte = 0U; byte < size; ++byte) {
            words[byte / 4U] |= static_cast<std::uint32_t>(data[byte]) << (8U * (byte % 4U));
        }
        messageRam(element) = elementExtended | (id & elementIdMask);
        messageRam(element + 4U) = static_cast<std::uint32_t>(size) << elementDlcPos;
        messageRam(element + 8U) = words[0];
        messageRam(element + 12U) = words[1];
        FDCAN2->TXBAR = 1UL << index;
    }
    return room;
}

bool Fdcan::receive(std::uint32_t& id, std::uint8_t* data, std::size_t& size)
{
    /* The controller sets INIT when it goes bus-off. Clearing it starts the recovery: the
     * controller joins again after 129 times 11 recessive bits. */
    if ((FDCAN2->CCCR & FDCAN_CCCR_INIT_Msk) != 0U) {
        FDCAN2->CCCR &= ~FDCAN_CCCR_INIT_Msk;
    }

    const std::uint32_t status = FDCAN2->RXF0S;
    const bool waiting = (status & FDCAN_RXF0S_F0FL_Msk) != 0U;
    if (waiting) {
        const std::uint32_t index = (status & FDCAN_RXF0S_F0GI_Msk) >> FDCAN_RXF0S_F0GI_Pos;
        const std::uint32_t element = rxFifo0Offset + (index * elementSize);
        const std::uint32_t first = messageRam(element);
        const std::uint32_t dlc = (messageRam(element + 4U) >> elementDlcPos) & elementDlcMask;
        const std::uint32_t words[2] = {messageRam(element + 8U), messageRam(element + 12U)};

        id = first & elementIdMask;
        /* Classic CAN: a code above 8 still means 8 bytes. A remote frame, refused by the filter,
         * would have no data: size 0, which no layer above accepts. */
        size = ((first & elementRemote) != 0U) ? 0U : ((dlc < largestSize) ? dlc : largestSize);
        for (std::size_t byte = 0U; byte < size; ++byte) {
            data[byte] = static_cast<std::uint8_t>((words[byte / 4U] >> (8U * (byte % 4U))) & 0xFFU);
        }
        /* The element is free for the controller from here. */
        FDCAN2->RXF0A = index;
    }
    return waiting;
}

void Fdcan::cancel()
{
    FDCAN2->TXBCR = allTxBuffers;
}

bool Fdcan::idle()
{
    return FDCAN2->TXBRP == 0U;
}

}  /* namespace nexus::fbl::stm32h533 */
