#pragma once

#include "empires_session.h"
#include <definitive/opl3.hpp>
#include <definitive/sound_stream.hpp>
#include <definitive/pack.hpp>
#include <optional>

namespace empires {
inline constexpr std::uint32_t pit_rate = 1193182, tick_cycles = 5041;
inline constexpr std::uint32_t pcm_rate = 48000;

class Audio {
    struct Write {
        std::uint64_t time;
        empires_audio_write data;
        const def::PackSound* sample{};
        int stream{};
        std::uint64_t binding{};
        std::optional<empires_setting_change> volume;
    };
    struct Source {
        def::Opl3 opl{pcm_rate};
        std::vector<std::int16_t> stereo;
        double phase{};
        std::uint16_t divisor{};
        bool gate{}, effects{};
        struct Replacement {
            const def::PackSound* sound{};
            std::uint64_t offset{};
            std::uint64_t binding{};
            float next();
        } cue, song;
        float music_gain{1}, effects_gain{1};
        void apply(const Write& write);
        void render(def::SoundBlock block);
    } source_;
    def::SoundStream stream_{pcm_rate, 1, pit_rate};
    std::vector<Write> pending_;
public:
    void submit(const empires_event& event);
    void replace(std::uint32_t tick, bool music, const def::PackItem* sample);
    void volumes(int music, int effects);
    std::span<const float> render(std::uint32_t through_tick);
};
}
