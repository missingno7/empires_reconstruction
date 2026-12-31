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
    const auto read = [&](auto&& self, std::string_view json, const std::string& prefix) -> void {
        const auto parsed = def::parse_settings_json(json);
        if (!parsed.warning.empty())
            std::cerr << file.string() << ": " << parsed.warning << '\n';
        for (const auto& item : parsed.members) {
            const auto key = prefix + item.key;
            const auto value = item.scalar();
            if (item.kind == def::JsonKind::compound &&
                (key == "audio" || key == "video" || key == "paths"))
                self(self, item.raw_value, key + '.');
            if (item.kind == def::JsonKind::boolean) {
                if (key == "video.fullscreen") fullscreen = value == "true";
                if (key == "video.integer_scaling") integer_scale = value == "true";
                if (key == "video.interpolation") smooth_motion = value == "true";
                if (key == "input.touch") touch = value == "true";
            }
            if (item.kind == def::JsonKind::string) {
                const std::u8string_view utf8(reinterpret_cast<const char8_t*>(value.data()), value.size());
                if (key == "paths.assets") assets = fs::path(utf8);
                if (key == "paths.saves") import_saves = fs::path(utf8);
            }
            double number = 0;
            if (item.kind == def::JsonKind::number && def::parse_setting_number(value, number)) {
                const auto percent = static_cast<int>(std::clamp(number, 0.0, 200.0));
                if (key == "audio.music_volume") music = percent;
                if (key == "audio.sound_volume") effects = percent;
            }
        }
    };
    read(read, content.text, {});
}

void Settings::store(const fs::path& file) const
{
    def::SettingsJsonWriter writer(1);
    writer.add("audio.music_volume", std::to_string(music), false);
    writer.add("audio.sound_volume", std::to_string(effects), false);
    writer.add("video.fullscreen", fullscreen ? "true" : "false", false);
    writer.add("video.integer_scaling", integer_scale ? "true" : "false", false);
    writer.add("video.interpolation", smooth_motion ? "true" : "false", false);
    writer.add("input.touch", touch ? "true" : "false", false);
    for (const auto& [key, path] : {std::pair{"paths.assets", assets}, {"paths.saves", import_saves}}) {
        const auto utf8 = path.u8string();
        writer.add(key, {reinterpret_cast<const char*>(utf8.data()), utf8.size()}, true);
    }
    std::string error;
    if (!def::write_settings_text(file, std::move(writer).finish(), error))
        throw std::runtime_error(error);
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
