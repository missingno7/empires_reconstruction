#include "host.hpp"
#include "startup.hpp"
#include "packs.hpp"
#include <SDL3/SDL_main.h>

int main(int argc, char** argv) try
{
    using namespace empires;
    const auto opt = arguments(argc, argv);
    if (opt.help) {
        std::cout << "empires_definitive [--assets DIR] [--saves DIR] [--debug]\n"
                     "  [--touch] [--fullscreen|--windowed] [--speaker|--tandy] [--mute] [--pack DIR]\n"
                     "  [--export-pack DIR | --check-pack DIR | --test-pack DIR]\n"
                     "  F3, F10 or gamepad Start opens Options during play. Pause pauses the game.\n";
        return 0;
    }
    def::sdl::separate_pointer_devices();
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
    def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires"};
    def::sdl::init_gamepads();
    const auto start = first_start(opt);
    if (!start) return 0;
    const auto& config = start->settings;
    const auto assets = utf8_path(config.assets);
    const auto* usage = SDL_getenv("DEF_PACK_USAGE");
    std::optional<Packs> packs;
    if (opt.pack_command() || !opt.packs.empty() || usage) {
        packs.emplace(assets, opt.sound);
        if (opt.pack_command()) return packs->command(opt);
        packs->load(opt.packs);
    }
    Saves saves(opt.saves ? path_from_utf8(opt.saves) : start->preferences / "saves", config.assets);
    const auto settings = config.controls();
    const empires_host_options host_options{settings.data(), settings.size(), config.debug};
    Session game({assets.c_str(), static_cast<std::uint16_t>(SDL_GetTicks()),
        saves.get(GAME_SAVE_ACTIVE), saves.get(GAME_SAVE_TRANSFER), opt.sound, !opt.mute, true}, &host_options);
    if (packs) game.use_packs(*packs);
    saves.migrate();
    Host host(config, start->settings_file(), game, saves, opt);
    host.run();
    if (usage) packs->report(path_from_utf8(usage));
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
