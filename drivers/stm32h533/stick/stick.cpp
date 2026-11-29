/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      drivers/stm32h533/stick/stick.cpp
 * @brief     The WS2812B LED stick on PC12, driven by SPI3 MOSI.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: HW-22
 *
 * SPI3 is a transmit-only master. Each bit of the stick is one SPI frame of 20 bits, a code of
 * ws2812.hpp. SCK and NSS are not routed to a pin: only MOSI is used. Both codes end low.
 *
 * The FIFO must not run dry inside write(): once it is empty MOSI is no longer held at the last
 * bit (below), so a gap can turn into a high and a wrong bit. The FIFO holds four frames, 5 us of
 * the wire, which covers the SysTick handler. A longer interrupt, CAN reception later, needs the
 * interrupts held off around write() or the frames fed by DMA.
 *
 * Between transfers MOSI follows the TxFIFO and its level is not defined (RM0481, "Controlling the
 * I/Os"): on the bench it rested high, the stick never latched and every LED went white. So PC12
 * belongs to SPI3 only during write(), and is a GPIO output driven low the rest of the time.
 */

#include "stm32h533/stick/stick.hpp"

#include "stm32h533/stick/ws2812.hpp"
#include "stm32h533xx.h"

namespace nexus::fbl::stm32h533 {

namespace {

constexpr std::uint32_t mosiPin = 12U;
/* PC12 is SPI3_MOSI on alternate function 6 (DS14539, alternate function table). */
constexpr std::uint32_t mosiAlternateFunction = 6U;

/* CFG2.COMM: 01 is simplex transmitter. */
constexpr std::uint32_t commTransmitOnly = 1U;
/* RCC_CCIPR3.SPI3SEL: 100 is per_ck (RM0481 section 11.8.42). */
constexpr std::uint32_t spi3SelPerCk = 4U;

/* The MSB of a byte: the stick takes each byte most significant bit first. */
constexpr std::uint8_t topBit = 0x80U;

/* Frames of all zeros sent before the data, while PC12 changes hands: the line is low either way. */
constexpr std::uint32_t leadingLowFrames = 2U;
constexpr std::uint32_t lowFrame = 0U;

/* A frame into the FIFO once there is room for it. MODF ends the wait too: after a mode fault SPI3
 * is off and TXP never comes, so the frame is dropped and the main loop keeps running. */
void push(std::uint32_t frame)
{
    /* A frame of 17 to 32 bits takes a word of the FIFO: one 32-bit write of TXDR is one frame.
     * The FIFO holds 16 bytes, four frames, 5 us of the wire. */
    while ((SPI3->SR & (SPI_SR_TXP | SPI_SR_MODF)) == 0U) {
    }
    SPI3->TXDR = frame;
}

/* PC12 to SPI3: MODER 10, alternate function. */
void mosiToSpi()
{
    GPIOC->MODER = (GPIOC->MODER & ~GPIO_MODER_MODE12_Msk) | GPIO_MODER_MODE12_1;
}

/* PC12 to a GPIO output: MODER 01. ODR bit 12 is 0 from reset and never set: the line is low. */
void mosiToLow()
{
    GPIOC->MODER = (GPIOC->MODER & ~GPIO_MODER_MODE12_Msk) | GPIO_MODER_MODE12_0;
}

}  /* namespace */

void Stick::init()
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOCEN;
    RCC->APB1LENR |= RCC_APB1LENR_SPI3EN;
    /* Reading the register back waits for the clocks to reach the peripherals. */
    static_cast<void>(RCC->APB1LENR);

    /* SPI3's kernel clock: per_ck, the HSI at 32 MHz (ws2812.hpp, spiKernelClockHz). The reset
     * value selects pll1_q_ck, and the PLL is off. */
    RCC->CCIPR3 = (RCC->CCIPR3 & ~RCC_CCIPR3_SPI3SEL_Msk) | (spi3SelPerCk << RCC_CCIPR3_SPI3SEL_Pos);

    /* PC12: pull-down first, so the line is low before anything drives it. Medium speed for the
     * 16 MHz edges, alternate function 6 ready for write(), then a low output until write(). */
    GPIOC->PUPDR = (GPIOC->PUPDR & ~GPIO_PUPDR_PUPD12_Msk) | GPIO_PUPDR_PUPD12_1;
    GPIOC->OSPEEDR = (GPIOC->OSPEEDR & ~GPIO_OSPEEDR_OSPEED12_Msk) | GPIO_OSPEEDR_OSPEED12_0;
    GPIOC->AFR[1] = (GPIOC->AFR[1] & ~GPIO_AFRH_AFSEL12_Msk) |
                    (mosiAlternateFunction << GPIO_AFRH_AFSEL12_Pos);
    GPIOC->BSRR = 1U << (mosiPin + 16U);
    mosiToLow();

    /* Written while SPE is 0: CFG1 and CFG2 are locked once SPI3 is on. SSI first, before CFG2
     * makes SPI3 a master: with SSM and SSI at 0, the internal NSS is low, SPI3 sees another
     * master the moment MASTER is set, raises MODF and drops back to slave (seen on the bench). */
    SPI3->CR1 = SPI_CR1_SSI;
    /* The prescaler and the frame size, from ws2812.hpp. FTHLV 0: TXP means room for one frame. */
    SPI3->CFG1 = (ws2812::mbrField(ws2812::baudPrescaler) << SPI_CFG1_MBR_Pos) |
                 (ws2812::dsizeField << SPI_CFG1_DSIZE_Pos);
    /* Master, transmit only, MSB first, mode 0. SSM with SSI set above: NSS is internal and held
     * high, or SPI3 would see another master and stop (MODF). AFCNTR: SPI3 keeps control of its
     * pins while it is off. It does not make MOSI low between transfers: write() sees to that. */
    SPI3->CFG2 = SPI_CFG2_MASTER | (commTransmitOnly << SPI_CFG2_COMM_Pos) | SPI_CFG2_SSM |
                 SPI_CFG2_AFCNTR;
    /* TSIZE 0: an endless transfer, the frames go out as the FIFO is filled. */
    SPI3->CR2 = 0U;
    SPI3->CR1 = SPI_CR1_SSI | SPI_CR1_SPE;
    /* The master starts with CSTART, then sends whatever reaches the FIFO. */
    SPI3->CR1 = SPI_CR1_SSI | SPI_CR1_SPE | SPI_CR1_CSTART;
}

void Stick::write(const std::uint8_t* bytes, std::size_t count)
{
    /* Low frames first, then PC12 to SPI3: MOSI shows a 0 whether the frame is still waiting in
     * the FIFO or already on the wire, so the hand-over makes no pulse. */
    for (std::uint32_t frame = 0U; frame < leadingLowFrames; ++frame) {
        push(lowFrame);
    }
    mosiToSpi();

    for (std::size_t index = 0U; index < count; ++index) {
        const std::uint8_t byte = bytes[index];
        for (std::uint32_t bit = 0U; bit < ws2812::bitsPerByte; ++bit) {
            const bool one = ((static_cast<std::uint32_t>(byte) << bit) & topBit) != 0U;
            const std::uint32_t code = one ? ws2812::codeOne : ws2812::codeZero;
            push(code);
        }
    }

    /* TXC: the FIFO is empty and the last frame is out (with TSIZE 0). Also set when SPI3 is off,
     * so a mode fault does not hang here. Then PC12 back to a low output: the latch. A short high
     * between the two would only clock a bit out of LED 8, to nothing. */
    while ((SPI3->SR & SPI_SR_TXC) == 0U) {
    }
    mosiToLow();
}

}  /* namespace nexus::fbl::stm32h533 */
