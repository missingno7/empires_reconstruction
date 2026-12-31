#include "host.hpp"
#include <SDL3/SDL_main.h>
#include <fstream>
#include <map>

int main(int argc, char** argv) try
{
    using namespace empires;
    const auto opt = arguments(1, argv);
    if (argc != 3 && argc != 4) throw std::invalid_argument("Expected ASSETS CAPTURE_DIR [PUZZLE_ACTIONS]");
    def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires touch proof"};
    const fs::path out(argv[2]);
    fs::create_directories(out);
    Saves saves(out / "saves", {});
    std::ifstream tape;
    unsigned seed = 0, stop = 0;
    if (argc == 4) {
        tape.open(argv[3]);
        if (!(tape >> seed >> stop)) throw std::runtime_error("Invalid puzzle tape");
    }
    Session game({argv[1], static_cast<std::uint16_t>(seed), nullptr, nullptr, EMPIRES_SPEAKER, false, true});
    Settings config;
    config.touch = true;
    config.smooth_motion = false;
    Host host(config, out / "empires.json", game, saves, opt);
    if (argc == 4) host.prove_puzzle(out, tape, stop);
    else host.prove_touch(out);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

#include "touch_client_proof.inc"
