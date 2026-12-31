#include "storage.hpp"

#include <definitive/settings_json.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace empires {
namespace {
fs::path record_path(const fs::path& directory, unsigned record)
{
    return directory / (record == GAME_SAVE_ACTIVE ? "AE000_061.rec" : "AE000_062.rec");
}

std::optional<Saves::Payload> read_payload(const fs::path& path)
{
    const auto file = def::read_text_file(path, GAME_SAVE_BYTES);
    if (file.status == def::TextReadStatus::Missing)
        return {};
    if (file.status != def::TextReadStatus::Loaded || file.text.size() != GAME_SAVE_BYTES)
        throw std::runtime_error("Invalid save payload: " + path.string());
    Saves::Payload bytes;
    std::copy(file.text.begin(), file.text.end(), bytes.begin());
    return bytes;
}
}

void Settings::load(const fs::path& file)
{
    std::vector<std::string> warnings;
    const auto content = def::read_settings_text(file, warnings);
    for (const auto& warning : warnings)
        std::cerr << warning << '\n';
    if (content.status != def::TextReadStatus::Loaded)
        return;
    const auto parsed = def::parse_settings_json(content.text);
    if (!parsed.warning.empty())
        std::cerr << file.string() << ": " << parsed.warning << '\n';
    for (const auto& item : parsed.members) {
        const auto& key = item.key;
        const auto value = item.scalar();
        if (item.kind == def::JsonKind::boolean) {
            if (key == "fullscreen") fullscreen = value == "true";
            if (key == "integer_scaling") integer_scale = value == "true";
            if (key == "interpolation") smooth_motion = value == "true";
            if (key == "touch_controls") touch = value == "true";
            if (key == "debug") debug = value == "true";
        }
        if (key == "data_directory" && item.kind == def::JsonKind::string)
            assets = fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(value.data()), value.size()));
        double number = 0;
        if (item.kind == def::JsonKind::number && def::parse_setting_number(value, number)) {
            const auto percent = static_cast<int>(std::clamp(number, 0.0, 200.0));
            if (key == "music_volume") music = percent;
            if (key == "sound_effects_volume") effects = percent;
        }
    }
}

void Settings::store(const fs::path& file) const
{
    def::SettingsJsonWriter writer(1);
    writer.add("music_volume", std::to_string(music), false);
    writer.add("sound_effects_volume", std::to_string(effects), false);
#ifndef __ANDROID__
    writer.add("fullscreen", fullscreen ? "true" : "false", false);
    writer.add("touch_controls", touch ? "true" : "false", false);
#endif
    writer.add("integer_scaling", integer_scale ? "true" : "false", false);
    writer.add("interpolation", smooth_motion ? "true" : "false", false);
    writer.add("debug", debug ? "true" : "false", false);
    const auto utf8 = assets.u8string();
    writer.add("data_directory", {reinterpret_cast<const char*>(utf8.data()), utf8.size()}, true);
    std::string error;
    if (!def::write_settings_text(file, std::move(writer).finish(), error))
        throw std::runtime_error(error);
}

std::vector<empires_setting> Settings::controls() const
{
    return {
        {EMPIRES_MUSIC_VOLUME, music, 0, 200, 10},
        {EMPIRES_SOUND_VOLUME, effects, 0, 200, 10},
        {EMPIRES_INTERPOLATION, smooth_motion, 0, 1, 1},
        {EMPIRES_INTEGER_SCALING, integer_scale, 0, 1, 1},
#ifndef __ANDROID__
        {EMPIRES_FULLSCREEN, fullscreen, 0, 1, 1},
        {EMPIRES_TOUCH_CONTROLS, touch, 0, 1, 1},
#endif
    };
}

void Settings::apply(const empires_setting_change& change)
{
    switch (change.name) {
    case EMPIRES_MUSIC_VOLUME: music = change.value; break;
    case EMPIRES_SOUND_VOLUME: effects = change.value; break;
    case EMPIRES_INTERPOLATION: smooth_motion = change.value != 0; break;
    case EMPIRES_FULLSCREEN: fullscreen = change.value != 0; break;
    case EMPIRES_INTEGER_SCALING: integer_scale = change.value != 0; break;
    case EMPIRES_TOUCH_CONTROLS: touch = change.value != 0; break;
    case EMPIRES_SETTING_COUNT: break;
    }
}

Saves::Saves(fs::path directory, const fs::path& previous) : directory_(std::move(directory))
{
    for (const auto record : {GAME_SAVE_ACTIVE, GAME_SAVE_TRANSFER}) {
        const auto i = record - GAME_SAVE_ACTIVE;
        const auto path = record_path(directory_, record);
        written_[i] = read_payload(path);
        data_[i] = written_[i];
        if (!data_[i] && !previous.empty() && previous != directory_)
            data_[i] = read_payload(record_path(previous, record));
    }
}

const std::uint8_t* Saves::get(unsigned record) const
{
    const auto& bytes = data_.at(record - GAME_SAVE_ACTIVE);
    return bytes ? bytes->data() : nullptr;
}

void Saves::migrate()
{
    for (const auto record : {GAME_SAVE_ACTIVE, GAME_SAVE_TRANSFER}) {
        const auto& original = data_[record - GAME_SAVE_ACTIVE];
        if (original) put(record, *original);
    }
}

void Saves::put(unsigned record, const Payload& bytes)
{
    auto& existing = written_.at(record - GAME_SAVE_ACTIVE);
    if (existing == bytes)
        return;
    fs::create_directories(directory_);
    const auto path = record_path(directory_, record);
    const auto result = def::write_text_file_atomic(path,
        {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    if (result.status != def::TextWriteStatus::Written)
        throw std::runtime_error("Could not save " + path.string() + ": " + result.error.message());
    existing = bytes;
}
}
