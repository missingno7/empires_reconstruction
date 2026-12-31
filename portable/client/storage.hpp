#pragma once

#include "empires_session.h"
#include <array>
#include <filesystem>
#include <optional>
#include <vector>

namespace empires {
namespace fs = std::filesystem;

struct Settings {
    int music = 100, effects = 100;
    bool fullscreen = false, integer_scale = false, touch = false;
    bool smooth_motion = true, debug = false;
    fs::path assets;
    std::vector<empires_setting> controls() const;
    void apply(const empires_setting_change& change);
    void load(const fs::path& file);
    void store(const fs::path& file) const;
};

class Saves {
public:
    using Payload = std::array<std::uint8_t, GAME_SAVE_BYTES>;
    Saves(fs::path directory, const fs::path& previous);
    const std::uint8_t* get(unsigned record) const;
    void migrate();
    void put(unsigned record, const Payload& bytes);
private:
    fs::path directory_;
    std::array<std::optional<Payload>, 2> data_, written_;
};
}
