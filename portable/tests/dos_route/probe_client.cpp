#include "session.hpp"
#include "packs.hpp"
#include "storage.hpp"

extern "C" {
#include "audio.h"
#include "sha256.h"
}

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace empires;
constexpr std::size_t visible_size = 320 * 200, palette_size = 256 * 3;

void require(bool condition, std::string_view message)
{
    if (!condition) throw std::runtime_error(std::string(message));
}

void storage(const fs::path& out)
{
    fs::create_directories(out / "old");
    const auto settings = out / "settings.json";
    std::ofstream(settings) << R"({"music_volume":80,"sound_effects_volume":43,"fullscreen":true,"integer_scaling":true,"touch_controls":true,"interpolation":false,"debug":true,"data_directory":"data"})";
    Settings initial;
    initial.load(settings);
    require(initial.music == 80 && initial.effects == 43 && initial.fullscreen && initial.integer_scale &&
            initial.touch && !initial.smooth_motion && initial.debug && initial.assets == "data",
            "Settings did not load");
    initial.store(settings);
    Settings current;
    current.load(settings);
    require(current.music == 80 && current.effects == 43 && current.fullscreen && current.integer_scale &&
            current.touch && !current.smooth_motion && current.debug && current.assets == "data",
            "Settings round trip failed");
    Saves::Payload active{}, transfer{};
    for (std::size_t i = 0; i < active.size(); ++i) {
        active[i] = static_cast<std::uint8_t>(i);
        transfer[i] = static_cast<std::uint8_t>(255 - i);
    }
    const auto target = out / "current";
    for (const auto* name : {"AE000_061.rec", "AE000_062.rec"}) fs::remove(target / name);
    Saves previous(out / "old", {});
    previous.put(61, active);
    previous.put(62, transfer);
    Saves imported(target, out / "old");
    require(std::equal(active.begin(), active.end(), imported.get(61)) &&
            std::equal(transfer.begin(), transfer.end(), imported.get(62)), "SDL save import failed");
    imported.put(61, transfer);
    imported.put(62, active);
    const Saves reopened(target, out / "old");
    require(std::equal(transfer.begin(), transfer.end(), reopened.get(61)) &&
            std::equal(active.begin(), active.end(), reopened.get(62)), "Client save round trip failed");
    const Saves original(out / "old", {});
    require(std::equal(active.begin(), active.end(), original.get(61)), "Client changed the legacy save");
}

void text_runs()
{
    constexpr std::array<std::uint8_t, 9> glyphs{0x13, ' ', 0x1b, ' ', 0x17, 0x18, ' ', 0x1d, 0x1e};
    game_text_run run{GAME_TEXT_DIALOG_BUTTON, glyphs.data(), glyphs.size(), 5, 6, 8, 102, 10, 0, 7, 7};
    const auto button = text(run);
    require(button.text == "F1 ↓ Enter Tab" && button.revealed_bytes == std::string_view("F1 ↓ ").size(),
            "Classic key labels or their reveal boundaries differ");
    require(button.bounds == def::LogicalSize{102, 10} && button.origin == def::Point2{6, 8} &&
            button.role == "dialog-button" && button.font == "empires/classic" && button.ink == 7u &&
            std::ranges::equal(button.glyphs, glyphs),
            "Semantic text metadata differs");
    run.revealed = 6;
    require(text(run).revealed_bytes == std::string_view("F1 ↓ Enter").size(),
            "The second glyph should reveal the complete key label");
}

struct Pictures {
    fs::path out;
    std::multimap<std::string, unsigned> reference;
    std::array<std::uint8_t, visible_size> last_indices;
    std::array<std::uint8_t, palette_size> last_palette;
    bool first = true;

    explicit Pictures(fs::path directory) : out(std::move(directory))
    {
        std::ifstream input(out / "pictures.txt");
        unsigned ordinal;
        std::string indices, palette;
        while (input >> ordinal >> indices >> palette)
            reference.emplace(indices + palette, ordinal);
    }

    void inspect(const empires_frame& frame)
    {
        if (reference.empty()) return;
        if (!first && std::equal(last_indices.begin(), last_indices.end(), frame.indices) &&
            std::equal(last_palette.begin(), last_palette.end(), frame.rgb6)) return;
        first = false;
        std::copy_n(frame.indices, visible_size, last_indices.begin());
        std::copy_n(frame.rgb6, palette_size, last_palette.begin());
        char indices[65], palette[65];
        sha256_hex(frame.indices, visible_size, indices);
        sha256_hex(frame.rgb6, palette_size, palette);
        const auto [begin, end] = reference.equal_range(std::string(indices) + palette);
        for (auto match = begin; match != end; ++match) {
            const auto path = out / (std::to_string(match->second) + ".client");
            std::ofstream output(path, std::ios::binary);
            output.write(reinterpret_cast<const char*>(frame.indices), visible_size);
            output.write(reinterpret_cast<const char*>(frame.rgb6), palette_size);
            require(bool(output), "Could not write matched picture");
        }
        reference.erase(begin, end);
    }
};

void replay(const char* assets, const fs::path& out, empires_audio_backend backend)
{
    std::ifstream tape(out / "actions.txt");
    unsigned seed, last_tick;
    require(bool(tape >> seed >> last_tick), "Missing recording header");
    const Saves import(out / "import", {});
    Session game({assets, static_cast<std::uint16_t>(seed), import.get(61), import.get(62), backend, true, true});
    const bool expect_changes = std::getenv("EMPIRES_PACK_CHANGED") != nullptr;
    std::optional<Packs> packs;
    if (const char* path = std::getenv("EMPIRES_PACK_PROBE")) {
        packs.emplace(assets, backend);
        const std::array directories{fs::path(path)};
        packs->load(directories);
        game.use_packs(*packs);
    }
    std::multimap<unsigned, empires_action> inputs;
    unsigned tick, kind, pressed, value;
    while (tape >> tick >> kind >> pressed >> value)
        inputs.emplace(tick, empires_action{static_cast<empires_action_kind>(kind), pressed != 0,
                                           static_cast<std::uint8_t>(value)});
    audio_mixer_init(pcm_rate);
    audio_mixer_set_music_volume(73);
    audio_mixer_set_effects_volume(141);
    game.audio.volumes(73, 141);
    Pictures pictures(out);
    std::map<int, unsigned> cues;
    int cue = -1;
    std::uint64_t cursor = 0;
    std::vector<std::int16_t> reference;
    std::vector<empires_action> actions;
    std::size_t runs = 0, nonzero = 0;
    std::map<std::string_view, std::size_t> scene_roles;
    std::size_t placed = 0;
    std::size_t changed_pictures = 0, changed_samples = 0;
    std::optional<std::uint32_t> shown;
    for (tick = 0; tick <= last_tick; ++tick) {
        actions.clear();
        const auto [begin, end] = inputs.equal_range(tick);
        for (auto action = begin; action != end; ++action) actions.push_back(action->second);
        const auto& frame = game.advance(tick, actions, [&](const auto& publication) {
            pictures.inspect(publication);
            for (std::size_t i = 0; i < publication.event_count; ++i) {
                const auto& event = publication.events[i];
                if (event.kind == EMPIRES_CUE_REQUEST) {
                    cue = event.value.cue;
                    ++cues[cue];
                }
                if (event.kind == EMPIRES_AUDIO_WRITE) {
                    const auto [command, a, b, effects] = event.value.audio;
                    audio_mixer_push_event_from(command, event.tick, a, b,
                                               effects ? AUDIO_ORIGIN_EFFECTS : AUDIO_ORIGIN_MUSIC);
                }
            }
        });
        runs += game.text_runs().size();
        for (const auto& object : game.scene().objects()) ++scene_roles[object.role];
        for (const auto& request : game.cues()) placed += request.position.has_value();
        if (packs && shown != frame.picture_generation) {
            shown = frame.picture_generation;
            if (!std::ranges::equal(game.picture().xrgb, game.picture(tick, false).xrgb))
                ++changed_pictures;
        }
        const auto pcm = game.audio.render(frame.wait.tick);
        reference.resize(pcm.size());
        audio_render(reference.data(), static_cast<int>(reference.size()));
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            if (pcm[i] != float(reference[i]) / 32768.0f) {
                ++changed_samples;
                if (!expect_changes) throw std::runtime_error("PCM difference at tick " + std::to_string(tick) +
                    ", sample " + std::to_string(cursor + i) + ", cue " + std::to_string(cue));
            }
            nonzero += reference[i] != 0;
        }
        cursor += pcm.size();
        if (frame.status == EMPIRES_FINISHED) break;
    }
    require(audio_mixer_dropped_events() == 0, "Legacy mixer dropped reference events");
    if (packs) {
        require(expect_changes ? changed_pictures > 0 && changed_samples > 0 : changed_pictures == 0,
                "Pack did not produce the expected picture and PCM results");
        packs->report(out / ("presenter-pack-usage-" + std::to_string(backend) + ".tsv"));
        std::cout << "Pack changed " << changed_pictures << " pictures and " << changed_samples << " samples\n";
    }
    std::cout << "backend " << backend << ", " << cursor << " PCM samples, " << nonzero
              << " audible, " << runs << " text runs; cues";
    for (const auto& [id, count] : cues) std::cout << ' ' << id << '=' << count;
    std::cout << "; " << placed << " positioned requests; scene";
    for (const auto& [role, count] : scene_roles) std::cout << ' ' << role << '=' << count;
    std::cout << '\n';
}
}

int main(int argc, char** argv)
{
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--text") text_runs();
        else if (argc == 3 && std::string_view(argv[1]) == "--storage") storage(argv[2]);
        else if (argc == 4) replay(argv[1], argv[2], static_cast<empires_audio_backend>(std::stoi(argv[3])));
        else throw std::invalid_argument("Expected ASSETS REPLAY_DIR BACKEND, --storage OUT, or --text");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
