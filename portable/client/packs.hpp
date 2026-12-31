#pragma once

#include "options.hpp"
#include <definitive/pack.hpp>

namespace empires {
namespace fs = std::filesystem;

class Packs {
    def::PackCatalog catalog_{"ancient-empires"};
    std::vector<def::PackLayer> layers_;
    def::PackUsage usage_;
public:
    explicit Packs(const std::string& assets, empires_audio_backend backend = EMPIRES_OPL);
    int command(const Options& options) const;
    void load(std::span<const fs::path> paths);
    bool paint(const empires_frame& frame, std::span<std::uint32_t> pixels, double tick) const;
    const def::PackItem* sound(bool music, int id) const;
    void report(const fs::path& out) const;
};
}
