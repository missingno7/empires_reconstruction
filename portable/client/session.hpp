#pragma once

#include "audio.hpp"
#include "scene.hpp"
#include "text.hpp"
#include <definitive/framebuffer.hpp>
#include <definitive/palette.hpp>
#include <functional>
#include <memory>

namespace empires {
class Packs;
class Session {
    using Handle = std::unique_ptr<empires_session, decltype(&empires_session_destroy)>;
    Handle run_;
    empires_frame frame_{};
    std::array<std::uint32_t, 320 * 200> pixels_{};
    Scene scene_;
    std::vector<def::SceneText> text_;
    std::vector<std::uint32_t> sampled_;
    std::uint64_t serial_{};
    std::uint64_t native_serial_{};
    const Packs* packs_{};
    void publish(const empires_frame& frame);
public:
    Audio audio;
    explicit Session(const empires_session_config& config, const empires_host_options* options = nullptr);
    void use_packs(const Packs& packs);
    using Publication = std::function<void(const empires_frame&)>;
    const empires_frame& advance(std::uint32_t tick, std::span<const empires_action> actions = {},
                                 const Publication& inspect = {});
    def::XrgbFrame picture() const { return {320, 200, pixels_, 1.0, 1, native_serial_}; }
    def::XrgbFrame picture(double tick, bool smooth);
    std::span<const def::SceneText> text_runs() const { return text_; }
    const def::SceneSnapshot& scene() const { return scene_.snapshot(); }
    std::span<const SceneCue> cues() const { return scene_.cues(); }
    bool save(unsigned record, std::span<std::uint8_t, GAME_SAVE_BYTES> bytes) const;
};
}
