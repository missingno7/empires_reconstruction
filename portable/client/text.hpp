#pragma once

#include "empires_session.h"
#include <definitive/overlay.hpp>

namespace empires {
struct Text {
    def::UiDraw draw;
    game_text_role role;
    unsigned font, ink;
    std::size_t revealed_bytes;
};

Text text(const game_text_run& run, std::uint32_t argb);
}
