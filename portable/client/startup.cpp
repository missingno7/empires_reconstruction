#include "startup.hpp"

#include <SDL3/SDL.h>
#include <definitive/sdl_paths.hpp>
#include <definitive/sdl_pointer.hpp>
#include <definitive/settings_json.hpp>
#include <definitive/sha256.h>

#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace empires {
std::string utf8_path(const fs::path& path)
{
    const auto value = path.u8string();
    return {value.begin(), value.end()};
}

namespace {
fs::path game_file(const fs::path& directory, std::string_view name)
{
    if (fs::is_regular_file(directory / name)) return directory / name;
    std::error_code error;
    for (fs::directory_iterator file(directory, error), end; file != end; file.increment(error)) {
        const auto candidate = utf8_path(file->path().filename());
        if (SDL_strcasecmp(candidate.c_str(), std::string(name).c_str()) == 0) return file->path();
    }
    return {};
}

std::string verify_data(const fs::path& dir)
{
    struct Archive { const char* name; std::size_t size; std::string_view digest; };
    constexpr Archive archives[]{
        {"AE000.DAT", 227560, "a4b8646cd9790c3f7b52e065a65cad1a2969c21eab39b12048bb2cba5bfb700e"},
        {"AE001.DAT", 383874, "17f2351c561ab4b11b1fda7c53a3694d8d0de86fa0c74a7d2d408e172933c809"}
    };
    std::string problems;
    for (const auto& archive : archives) {
        const auto path = game_file(dir, archive.name);
        std::string reason;
        if (path.empty()) reason = " is missing";
        else {
            std::error_code error;
            if (fs::file_size(path, error) != archive.size || error) reason = " has the wrong size";
            else {
                auto input = def::read_text_file(path, archive.size);
                if (input.status != def::TextReadStatus::Loaded || input.text.size() != archive.size)
                    reason = " cannot be read";
                else {
                    if (archive.size == 227560) {
                        // Original DOS progress can change only these two payloads.
                        std::fill_n(input.text.begin() + 141568, GAME_SAVE_BYTES, '\0');
                        std::fill_n(input.text.begin() + 141840, GAME_SAVE_BYTES, '\0');
                    }
                    std::uint8_t digest[32];
                    def_sha256(input.text.data(), input.text.size(), digest);
                    constexpr std::string_view hex = "0123456789abcdef";
                    std::string result;
                    for (auto byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
                    if (result != archive.digest) reason = " does not match the supported Ancient Empires data";
                }
            }
        }
        if (!reason.empty()) problems += std::string(archive.name) + reason + ".\n";
    }
    return problems;
}

#ifndef __ANDROID__
struct FolderChoice {
    std::string path, error;
    std::atomic<bool> ready{false};
};

void SDLCALL chosen(void* context, const char* const* paths, int)
{
    auto& result = *static_cast<FolderChoice*>(context);
    if (!paths) result.error = SDL_GetError();
    else if (*paths) result.path = *paths;
    result.ready.store(true);
}

std::optional<fs::path> choose_folder(const fs::path& from)
{
    FolderChoice result;
    const auto initial = utf8_path(from);
    SDL_ShowOpenFolderDialog(chosen, &result, nullptr, initial.empty() ? nullptr : initial.c_str(), false);
    while (!result.ready.load()) {
        SDL_Event event;
        SDL_WaitEventTimeout(&event, 50);
    }
    if (!result.error.empty()) throw std::runtime_error("Could not open the folder picker. " + result.error);
    if (result.path.empty()) return {};
    return path_from_utf8(result.path);
}
#endif
}

std::optional<Start> first_start(const Options& opt)
{
    Start start;
    start.preferences = def::sdl::preferences("Definitive", "Ancient Empires");
    if (start.preferences.empty()) throw std::runtime_error("Could not find the user preferences directory");
    auto& config = start.settings;
    const auto base = def::sdl::base_path();
    const auto local = base / "empires.json";
    const auto sibling = base.parent_path() / "sdl3" / "empires.json";
    if (fs::exists(start.settings_file())) config.load(start.settings_file());
    else config.load(opt.legacy ? path_from_utf8(opt.legacy) : fs::exists(local) ? local : sibling);

    fs::path selected = config.assets;
    const auto* environment = SDL_getenv("EMPIRES_ASSETS");
    if (opt.assets) selected = path_from_utf8(opt.assets);
    else if (selected.empty() && environment) selected = path_from_utf8(environment);
    if (selected.empty())
        for (const auto& candidate : {base, base / "assets", fs::path("assets")})
            if (verify_data(candidate).empty()) { selected = candidate; break; }

    for (;;) {
        const auto problems = verify_data(selected.empty() ? fs::path("assets") : selected);
        if (problems.empty()) break;
#ifndef __ANDROID__
        if (!opt.assets && !environment && !opt.pack_command() && !opt.frames) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Choose Ancient Empires data",
                (problems + "Choose the folder with AE000.DAT and AE001.DAT from your original game.").c_str(),
                nullptr);
            const auto directory = choose_folder(selected);
            if (!directory) return {};
            selected = *directory;
            continue;
        }
#endif
        throw std::runtime_error(problems);
    }
    config.assets = selected;
    if (!opt.pack_command()) config.store(start.settings_file());
#ifndef __ANDROID__
    if (opt.fullscreen >= 0) config.fullscreen = opt.fullscreen != 0;
    config.touch |= opt.touch || def::sdl::has_touchscreen();
#else
    config.touch = true;
#endif
    if (opt.music >= 0) config.music = opt.music;
    if (opt.effects >= 0) config.effects = opt.effects;
    return start;
}
}
