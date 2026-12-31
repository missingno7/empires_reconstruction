#include "packs.hpp"
#include "audio.hpp"

#include <definitive/palette.hpp>
#include <definitive/sdl_pack.hpp>
#include <exception>
#include <iostream>
#include <unordered_map>

namespace empires {
namespace {
std::string artwork_name(const empires_art_item& art)
{
    const unsigned record = art.record;
    const auto part = std::to_string(art.part);
    if (art.kind == EMPIRES_ART_GLYPH)
        return std::string(record == 0 ? "font/classic/glyph-" : "font/alternate/glyph-") + part;
    if (record == 4) {
        std::string pose = "pose-";
        if (art.part == 0) pose = "idle-";
        else if (art.part <= 8) pose = "walk-";
        else if (art.part <= 11) pose = "jump-fall-";
        else if (art.part <= 15) pose = "exit-";
        return "explorer/" + pose + part;
    }
    if (record >= 0x14 && record <= 0x16)
        return "actors/chamber-sheet-" + std::to_string(record - 0x13) + "/frame-" + part;
    if (record >= 0x49 && record <= 0x51)
        return "actors/chapter-sheet-" + std::to_string(record - 0x48) + "/frame-" + part;
    if (record == 0x55 || record == 0x56)
        return "actors/map-sheet-" + std::to_string(record - 0x54) + "/frame-" + part;
    if (record == 0x3f) return "hud/panel-part-" + part;
    if (record == 0x2f) return "chamber/platform-horizontal";
    if (record == 0x30) return "chamber/platform-vertical";
    if (record == 0x2c) return "icons/artifact";
    if (record == 0x2d) return "icons/energy";
    if (record >= 0x27 && record <= 0x2b) {
        constexpr std::string_view names[]{"switch-up", "lever-set", "trigger", "switch-down", "lever-reset"};
        return "icons/" + std::string(names[record - 0x27]);
    }
    if (record == 0x33) return "pages/publisher-splash";
    if (record == 0x34) return "intro/sprite-" + part;
    if (record >= 0x103f && record < 0x1073)
        return "puzzle/set-" + std::to_string(record - 0x103f) + "/part-" + part;
    if (record >= 0x1015 && record <= 0x101d)
        return "chamber/terrain-sheet-" + std::to_string(record - 0x1014) + "/tile-" + part;
    const auto kind = art.width >= 200 ? "pages/" : "icons/";
    return kind + std::string("archive-") + std::to_string(record >> 12) + "/record-" +
        std::to_string(record & 0xfff) + "/part-" + part;
}

void add_art(def::PackCatalog& catalog, const empires_art_item* source)
{
    if (catalog.find(source->asset)) return;
    def::PackItem item;
    item.name = artwork_name(*source);
    item.kind = source->kind == EMPIRES_ART_GLYPH ? def::PackKind::glyph :
        item.name.starts_with("chamber/terrain") ? def::PackKind::tile :
        item.name.starts_with("pages/") ? def::PackKind::layer : def::PackKind::image;
    item.binding = source->asset;
    item.original_number = source->record;
    item.width = source->width;
    item.height = source->height;
    item.where = "Decoded archive record " + std::to_string(source->record) + ", part " +
                 std::to_string(source->part);
    const std::size_t count = std::size_t(source->width) * source->height;
    std::vector<std::uint8_t> indices(source->indices, source->indices + count), mask;
    if (source->mask) mask.assign(source->mask, source->mask + count);
    std::vector<def::Color> palette;
    for (unsigned i = 0; i < 768; i += 3)
        palette.push_back(def::rgb6(source->palette[i], source->palette[i+1], source->palette[i+2],
                                    def::Expansion::RepeatBits));
    item.frames.push_back(std::make_shared<def::Image>(item.width, item.height, std::move(indices),
                                                       std::move(palette), std::move(mask)));
    catalog.add(std::move(item));
}

std::uint64_t sound_key(bool music, unsigned item)
{
    return (music ? 0x200000000ull : 0x100000000ull) | item;
}

void add_sound(def::PackCatalog& catalog, const std::string& assets, empires_audio_backend backend,
               bool music, unsigned number, std::string name)
{
    Audio audio;
    struct Capture { Audio& audio; std::exception_ptr error; } capture{audio, {}};
    const auto ticks = empires_classic_sound(assets.c_str(), backend, music, number,
        [](void* context, const empires_event* event) {
            auto& out = *static_cast<Capture*>(context);
            if (!out.error) try { out.audio.submit(*event); }
                            catch (...) { out.error = std::current_exception(); }
        }, &capture);
    if (capture.error) std::rethrow_exception(capture.error);
    if (!ticks) throw std::runtime_error("Could not decode " + name);
    def::PackItem item;
    item.name = std::move(name);
    item.kind = music ? def::PackKind::music : def::PackKind::sound;
    item.binding = sound_key(music, number);
    item.original_number = int(number);
    item.where = music ? "One pass of the classic music sequencer" : "Classic driver cue";
    item.sound.rate = pcm_rate;
    for (const float sample : audio.render(ticks))
        item.sound.pcm.push_back(static_cast<std::int16_t>(sample * 32768.0f));
    catalog.add(std::move(item));
}
}

Packs::Packs(const std::string& assets, empires_audio_backend backend)
{
    struct CatalogCapture { def::PackCatalog& catalog; std::exception_ptr error; } capture{catalog_, {}};
    const bool loaded = empires_classic_art(assets.c_str(), [](void* context, const empires_art_item* item) {
        auto& out = *static_cast<CatalogCapture*>(context);
        if (!out.error) try { add_art(out.catalog, item); }
                        catch (...) { out.error = std::current_exception(); }
    }, &capture);
    if (capture.error) std::rethrow_exception(capture.error);
    if (!loaded)
        throw std::runtime_error("Could not decode the classic art catalog");
    constexpr std::string_view cues[]{"scroll-use", "explorer-hit", "artifact-pickup", "energy-pickup",
        "effect-04", "effect-05", "effect-06", "effect-07", "switch", "round-choice",
        "board-unit", "land", "jump", "chamber-exit", "puzzle-pickup", "beam-reflected",
        "strong-jump", "scroll-unavailable", "effect-18", "effect-19", "flashlight", "round-marker",
        "light-switch", "invalid-action", "intro-stream", "chapter-ending", "puzzle-place", "puzzle-solved"};
    for (unsigned i = 0; i < std::size(cues); ++i)
        add_sound(catalog_, assets, backend, false, i, "cues/" + std::string(cues[i]));
    add_sound(catalog_, assets, backend, true, 49, "music/map");
    add_sound(catalog_, assets, backend, true, 53, "music/intro");
    add_sound(catalog_, assets, backend, true, 67, "music/chapter-map");
    add_sound(catalog_, assets, backend, true, 69, "music/chapter-ending");
    for (unsigned i = 0; i < 8; ++i)
        add_sound(catalog_, assets, backend, true, 0x1073 + 2*i, "music/chamber-track-" + std::to_string(i + 1));
}

int Packs::command(const Options& options) const
{
    const auto command = def::select_pack_command(options.export_dir, options.check_dir, options.test_dir);
    if (!command) return 0;
    const int status = def::run_pack_command(*command, catalog_, def::sdl::read_pack_png);
    if (command->kind == def::PackCommand::export_art && !status)
        std::cout << "Exported " << catalog_.items().size() << " items. Keep this folder private.\n";
    return status;
}

void Packs::load(std::span<const fs::path> paths)
{
    def::sdl::append_pack_layers(layers_, catalog_, paths);
}

bool Packs::paint(const empires_frame& frame, std::span<std::uint32_t> pixels, double tick) const
{
    if (!frame.art) return false;
    struct Choice { const def::PackItem* item{}; const def::Image* image{}; bool drawn{}; };
    std::unordered_map<std::uint32_t, Choice> choices;
    def::Palette palette;
    for (std::size_t i = 0; i < palette.size(); ++i)
        palette[i] = def::rgb6(frame.rgb6[i*3], frame.rgb6[i*3+1], frame.rgb6[i*3+2], def::Expansion::RepeatBits);
    constexpr double seconds_per_tick = 5041.0 / 1193182.0;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        const auto& source = frame.art[i];
        if (!source.asset) continue;
        auto [choice, added] = choices.try_emplace(source.asset);
        auto& selected = choice->second;
        if (added) {
            selected.item = def::request_pack(layers_, source.asset);
            if (selected.item) selected.image = def::pack_frame(selected.item,
                def::pack_animation(*selected.item, tick * seconds_per_tick, source.asset));
        }
        if (!selected.image || source.x >= selected.item->width || source.y >= selected.item->height) continue;
        const int x = (2 * source.x + 1) * selected.image->width() / (2 * selected.item->width);
        const int y = (2 * source.y + 1) * selected.image->height() / (2 * selected.item->height);
        const auto color = selected.image->pixel(x, y, palette);
        if (color.a == 0) continue;
        pixels[i] = def::xrgb(color);
        selected.drawn = true;
    }
    bool drawn = false;
    for (const auto& [asset, chosen] : choices)
        if (chosen.drawn) { def::PackUsage::record(asset, def::PackUse::drawn); drawn = true; }
    return drawn;
}

void Packs::report(const fs::path& out) const { usage_.report(out, catalog_); }

const def::PackItem* Packs::sound(bool music, int id) const
{
    return id < 0 ? nullptr : def::request_pack(layers_, sound_key(music, unsigned(id)));
}
}
