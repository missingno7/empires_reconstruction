#pragma once

#include "options.hpp"
#include "storage.hpp"

namespace empires {
struct Start {
    Settings settings;
    fs::path preferences;
    fs::path settings_file() const { return preferences / "settings.json"; }
};

std::optional<Start> first_start(const Options& options);
std::string utf8_path(const fs::path& path);
}
