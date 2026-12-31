#include "audio.hpp"

#include <definitive/pulse.hpp>
#include <algorithm>
#include <cmath>

namespace empires {
void Audio::Source::apply(const Write& write)
{
    if (write.volume) {
        auto& gain = write.volume->name == EMPIRES_MUSIC_VOLUME ? music_gain : effects_gain;
        gain = float(write.volume->value) / 100.0f;
        return;
    }
    if (write.stream) {
        (write.stream == 2 ? song : cue) = {write.sample, 0, write.binding};
        return;
    }
    const auto [kind, a, b, from_effect] = write.data;
    switch (kind) {
    case EMPIRES_OPL_WRITE:
        opl.write(a, static_cast<std::uint8_t>(b));
        break;
    case EMPIRES_PIT_DIVISOR:
        divisor = a;
        effects = from_effect;
        break;
    case EMPIRES_SPEAKER_GATE:
        gate = a != 0;
        effects = from_effect;
        break;
    case EMPIRES_NIBBLE_WRITE:
        break;
    }
}

float Audio::Source::Replacement::next()
{
    if (!sound) return 0;
    const auto index = offset / pcm_rate;
    if (index >= sound->pcm.size()) return 0;
    if (!offset) def::PackUsage::record(binding, def::PackUse::played);
    offset += sound->rate;
    return float(sound->pcm[index]) / 32768.0f;
}

void Audio::Source::render(def::SoundBlock block)
{
    stereo.resize(block.frames * 2);
    opl.render_stereo(stereo);
    const float speaker_gain = 0.06f * (effects ? effects_gain : music_gain);
    for (std::size_t i = 0; i < block.frames; ++i) {
        float speaker = 0;
        if (gate && divisor) {
            speaker = static_cast<float>(def::Pulse::level(phase, 1.0, 0.5));
            phase = std::fmod(phase + (double(pit_rate) / divisor) / pcm_rate, 1.0);
        } else {
            phase = 0;
        }
        // The classic mixer takes the left sample and quantizes once after mixing.
        const float opl_sample = float(stereo[2 * i]) / 32768.0f;
        const float classic_music = song.sound ? 0 : opl_sample * 0.25f * music_gain;
        const float classic_speaker = (effects ? cue.sound : song.sound) ? 0 : speaker * speaker_gain;
        const float mixed = classic_music + classic_speaker + cue.next() * effects_gain + song.next() * music_gain;
        const auto pcm = static_cast<std::int16_t>(std::clamp(mixed, -1.0f, 1.0f) * 32767.0f);
        block.music[i] += float(pcm) / 32768.0f;
    }
}

void Audio::replace(std::uint32_t tick, bool music, const def::PackItem* sample)
{
    pending_.push_back({(std::uint64_t(tick) + 3) * tick_cycles, {},
        sample ? &sample->sound : nullptr, music ? 2 : 1, sample ? sample->binding : 0, {}});
}

void Audio::submit(const empires_event& event)
{
    if (event.kind == EMPIRES_AUDIO_WRITE)
        pending_.push_back({(std::uint64_t(event.tick) + 3) * tick_cycles, event.value.audio, nullptr, 0, 0, {}});
    else if (event.kind == EMPIRES_SETTING_CHANGE &&
             (event.value.setting.name == EMPIRES_MUSIC_VOLUME || event.value.setting.name == EMPIRES_SOUND_VOLUME))
        pending_.push_back({(std::uint64_t(event.tick) + 3) * tick_cycles, {}, nullptr, 0, 0, event.value.setting});
}

void Audio::volumes(int music, int effects)
{
    source_.music_gain = float(std::clamp(music, 0, 200)) / 100.0f;
    source_.effects_gain = float(std::clamp(effects, 0, 200)) / 100.0f;
}

std::span<const float> Audio::render(std::uint32_t through_tick)
{
    const auto time = std::uint64_t(through_tick) * tick_cycles;
    const auto till = std::upper_bound(pending_.begin(), pending_.end(), time,
        [](auto tick, const Write& write) { return tick < write.time; });
    const auto pcm = stream_.advance(time, std::span<const Write>(pending_.begin(), till),
                                    [](const Write& write) { return write.time; }, source_);
    pending_.erase(pending_.begin(), till);
    return pcm;
}
}
