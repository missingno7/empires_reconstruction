#pragma once

#include "empires_session.h"
#include <definitive/motion.hpp>
#include <definitive/sound_emitter.hpp>
#include <array>
#include <span>

namespace empires {
struct SceneCue {
    std::uint32_t tick;
    int cue;
    std::uint64_t epoch;
    std::optional<def::VisualId> source;
    std::optional<def::AudioPoint> position;
};

class Scene {
    struct BeamPoint { int x, y; std::uint8_t ink; bool present; };
    def::SceneSnapshot snapshot_{0, {}, {}};
    def::SceneMotion motion_;
    std::optional<std::uint32_t> revision_;
    std::vector<std::uint8_t> indices_, visible_;
    std::vector<SceneCue> cues_;
    std::array<BeamPoint, 24> beam_{}, previous_beam_{};
public:
    void begin_advance() { cues_.clear(); }
    void publish(const empires_frame& frame);
    const def::SceneSnapshot& snapshot() const { return snapshot_; }
    std::span<const SceneCue> cues() const { return cues_; }
    std::span<const std::uint8_t> sample(const empires_frame& frame, double tick);
};
}
