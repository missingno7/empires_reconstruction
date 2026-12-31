#include "host.hpp"
#include <SDL3/SDL_main.h>
#include <fstream>
#include <map>

int main(int argc, char** argv) try
{
    using namespace empires;
    const auto opt = arguments(1, argv);
    if (argc != 3 && argc != 4) throw std::invalid_argument("Expected ASSETS CAPTURE_DIR [PUZZLE_ACTIONS|--options|--settings|--debug]");
    def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires touch proof"};
    const fs::path out(argv[2]);
    fs::create_directories(out);
    Saves saves(out / "saves", {});
    std::ifstream tape;
    unsigned seed = 0, stop = 0;
    std::string_view proof;
    if (argc == 4 && std::string_view(argv[3]).starts_with("--")) proof = argv[3];
    else if (argc == 4) {
        tape.open(argv[3]);
        if (!(tape >> seed >> stop)) throw std::runtime_error("Invalid puzzle tape");
    }
    Settings config;
    config.touch = true;
    config.smooth_motion = false;
    config.debug = proof == "--debug";
    const auto settings = config.controls();
    const empires_host_options host_options{settings.data(), settings.size(), config.debug};
    Session game({argv[1], static_cast<std::uint16_t>(seed), nullptr, nullptr, EMPIRES_SPEAKER, false, true},
                 &host_options);
    const auto file = out / "settings.json";
    config.store(file);
    Host host(config, file, game, saves, opt);
    if (tape.is_open()) host.prove_puzzle(out, tape, stop);
    else host.prove_touch(out, proof);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

#include "touch_client_proof.inc"
