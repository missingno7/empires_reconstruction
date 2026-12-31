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

def::SceneText text(const game_text_run& run)
{
    constexpr std::string_view roles[]{"text", "menu-label", "dialog-title", "dialog-body",
        "dialog-button", "intro-caption", "hud-prompt", "slot-name", "slot-status", "slot-value",
        "player-entry"};
    def::SceneText result;
    result.role = roles[run.role];
    result.origin = {double(run.x), double(run.y)};
    result.ink = run.palette_index;
    result.font = run.font == 0 ? "empires/classic" : "empires/classic-alternate";
    result.bounds = def::LogicalSize{double(run.width), double(run.height)};
    if (run.length) result.glyphs.assign(run.glyphs, run.glyphs + run.length);
    result.revealed_bytes = 0;
    for (std::size_t i = 0; i < run.length; ++i) {
        const auto code = run.glyphs[i];
        const auto pair = i + 1 < run.length ? key_pair(code, run.glyphs[i + 1]) : std::string_view{};
        if (!pair.empty()) {
            result.text += pair;
            ++i;
        } else if (code >= 0x20 && code <= 0x7e) {
            result.text.push_back(static_cast<char>(code));
        } else {
            result.text += glyph(code);
        }
        if (i < run.revealed)
            result.revealed_bytes = result.text.size();
    }
    return result;
}
}
