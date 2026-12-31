#include "text.hpp"

namespace empires {
namespace {
std::string_view glyph(std::uint8_t code)
{
    switch (code) {
    case 0x10: return "F3";
    case 0x11: return "Space";
    case 0x12: return "bar";
    case 0x13: return "F1";
    case 0x14: return "F2";
    case 0x16: return "F";
    case 0x17: return "En";
    case 0x18: return "ter";
    case 0x19: return "←";
    case 0x1a: return "→";
    case 0x1b: return "↓";
    case 0x1c: return "↑";
    case 0x1d: return "T";
    case 0x1e: return "ab";
    case 0x1f: return "Esc";
    case 0x7f: return "↵";
    default: return "�";
    }
}

std::string_view key_pair(std::uint8_t first, std::uint8_t second)
{
    if (first == 0x11 && second == 0x12) return "Spacebar";
    if (first == 0x17 && second == 0x18) return "Enter";
    if (first == 0x1d && second == 0x1e) return "Tab";
    return {};
}
}

Text text(const game_text_run& run, std::uint32_t argb)
{
    Text result{{def::UiDraw::Kind::text, {run.x, run.y, run.width, run.height},
                 argb | 0xff000000u, {}, 0, def::UiDraw::Align::left, run.height},
                run.role, run.font, run.color, 0};
    for (std::size_t i = 0; i < run.length; ++i) {
        const auto code = run.glyphs[i];
        const auto pair = i + 1 < run.length ? key_pair(code, run.glyphs[i + 1]) : std::string_view{};
        if (!pair.empty()) {
            result.draw.label += pair;
            ++i;
        } else if (code >= 0x20 && code <= 0x7e) {
            result.draw.label.push_back(static_cast<char>(code));
        } else {
            result.draw.label += glyph(code);
        }
        if (i < run.revealed)
            result.revealed_bytes = result.draw.label.size();
    }
    return result;
}
}
