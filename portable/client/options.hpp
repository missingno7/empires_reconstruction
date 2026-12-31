#pragma once
#include "empires_session.h"
#include <filesystem>
#include <string_view>
#include <vector>

namespace empires {
struct Options {
    const char* assets{}, *saves{}, *legacy{};
    int music = -1, effects = -1, fullscreen = -1;
    unsigned frames = 0;
    bool touch{}, mute{}, help{};
    empires_audio_backend sound = EMPIRES_OPL;
    std::filesystem::path export_dir, check_dir, test_dir;
    std::vector<std::filesystem::path> packs;
    bool pack_command() const { return !export_dir.empty() || !check_dir.empty() || !test_dir.empty(); }
};
Options arguments(int argc, char** argv);
std::filesystem::path path_from_utf8(std::string_view path);
}
