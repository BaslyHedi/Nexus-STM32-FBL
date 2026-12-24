/*
 * SPDX-License-Identifier: Apache-2.0
 * SPDX-FileCopyrightText: 2026 Hedi Basly
 */

/**
 * @file      src/leds/display.hpp
 * @brief     Shows a look on LD2 and on the stick, with the progress of a download.
 *
 * Element:   Nexus-Physical-01-04 (bootloader)
 * Decisions: SW-03
 *
 * It takes the two outputs as types with a static write(), so it has no hardware dependency. An
 * output is written only when what it shows changes (docs/led-patterns.md, "The pipeline").
 */

#ifndef NEXUS_SRC_LEDS_DISPLAY_HPP
#define NEXUS_SRC_LEDS_DISPLAY_HPP

#include <cstdint>

#include "leds/compose.hpp"
#include "leds/looks.hpp"
#include "leds/player.hpp"
#include "leds/render.hpp"

namespace nexus::fbl::leds {

template <class Ld2, class Stick>
class Display {
public:
    /* Shows a look from its first step, both outputs on the same tick. Showing the look that is
     * already on changes nothing, so the caller can pass the current one on each pass. */
    void show(const Look& look, std::uint32_t nowMs) noexcept
    {
        if (look_ != &look) {
            look_ = &look;
            ld2_.start(look.ld2, nowMs);
            stick_.start(look.stick, nowMs);
            starting_ = true;
        }
    }

    /* received and size count only for a look with a progress. A size of 0: not known yet. Called at most once per millisecond with a new time, which
     * leaves the stick the low it latches on between two writes. */
    void update(std::uint32_t nowMs, std::uint32_t received, std::uint32_t size) noexcept
    {
        if ((look_ != nullptr) && (starting_ || (nowMs != updatedMs_))) {
            updatedMs_ = nowMs;
            if (ld2_.update(nowMs) || starting_) {
                Ld2::write(ld2_.frame());
            }
            static_cast<void>(stick_.update(nowMs));
            const std::uint32_t frame = look_->progress ? combine(stick_.frame(), fillFrame(fill(received, size)))
                                                         : stick_.frame();
            if ((frame != shownFrame_) || starting_) {
                const StickBytes out = render(frame, look_->colour, look_->background);
                Stick::write(out.bytes, stickBytes);
                shownFrame_ = frame;
            }
            starting_ = false;
        }
    }

    /* Both outputs dark. The stick keeps its last frame over a reset, so this comes before one. */
    void blank() noexcept
    {
        const StickBytes out = render(0U, colours::off, colours::off);
        Ld2::write(0U);
        Stick::write(out.bytes, stickBytes);
        look_ = nullptr;
    }

private:
    const Look* look_ = nullptr;
    Player ld2_ = {};
    Player stick_ = {};
    std::uint32_t shownFrame_ = 0U;
    std::uint32_t updatedMs_ = 0U;
    bool starting_ = false;
};

}  /* namespace nexus::fbl::leds */

#endif
