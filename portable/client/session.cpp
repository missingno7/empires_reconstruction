#include "session.hpp"
#include "packs.hpp"

#include <algorithm>
#include <stdexcept>

namespace empires {
namespace {
void expand(const empires_frame& frame, std::span<const std::uint8_t> indices,
            std::span<std::uint32_t> pixels)
{
    std::array<std::uint32_t, 256> palette;
    for (std::size_t i = 0; i < palette.size(); ++i) {
        const auto* rgb = frame.rgb6 + i * 3;
        palette[i] = def::xrgb(def::rgb6(rgb[0], rgb[1], rgb[2], def::Expansion::RepeatBits));
    }
    std::transform(indices.begin(), indices.end(), pixels.begin(),
                   [&](std::uint8_t index) { return palette[index]; });
}
}

Session::Session(const empires_session_config& config, const empires_host_options* options)
    : run_(empires_session_create_with_options(&config, options), empires_session_destroy)
{
    if (!run_)
        throw std::runtime_error("Could not start Ancient Empires");
}

void Session::publish(const empires_frame& frame)
{
    expand(frame, {frame.indices, pixels_.size()}, pixels_);
    native_serial_ = ++serial_;
}

void Session::use_packs(const Packs& packs)
{
    if (!empires_session_enable_art(run_.get()))
        throw std::runtime_error("Could not start the pack raster");
    packs_ = &packs;
}

def::XrgbFrame Session::picture(double tick, bool smooth)
{
    if (packs_) {
        sampled_.assign(pixels_.begin(), pixels_.end());
        if (packs_->paint(frame_, sampled_, tick)) return {320, 200, sampled_, 1.0, 1, ++serial_};
    }
    if (!smooth) return picture();
    const auto indices = scene_.sample(frame_, tick);
    if (indices.empty()) return picture();
    sampled_.resize(indices.size());
    expand(frame_, indices, sampled_);
    return {320, 200, sampled_, 1.0, 1, ++serial_};
}

const empires_frame& Session::advance(std::uint32_t tick, std::span<const empires_action> actions,
                                      const Publication& inspect)
{
    text_.clear();
    scene_.begin_advance();
    for (unsigned handoff = 0; handoff < 4096; ++handoff) {
        const auto previous = frame_;
        if (!empires_session_advance(run_.get(), tick, actions.data(), actions.size(), &frame_))
            throw std::runtime_error("Could not advance Ancient Empires");
        actions = {};
        if (frame_.status == EMPIRES_ERROR)
            throw std::runtime_error(frame_.error);
        if (inspect)
            inspect(frame_);
        scene_.publish(frame_);
        for (std::size_t i = 0; i < frame_.event_count; ++i) {
            const auto& event = frame_.events[i];
            audio.submit(event);
            if (event.kind != EMPIRES_TEXT_RUN)
                continue;
            text_.push_back(text(event.value.text));
        }
        if (packs_) {
            if (frame_.active_cue != previous.active_cue || frame_.cue_instance != previous.cue_instance)
                audio.replace(frame_.wait.tick, false, packs_->sound(false, frame_.active_cue));
            if (frame_.active_music != previous.active_music || frame_.music_instance != previous.music_instance)
                audio.replace(frame_.wait.tick, true, packs_->sound(true, frame_.active_music));
        }
        if (frame_.status == EMPIRES_FINISHED ||
            (handoff && frame_.wait.reason == previous.wait.reason &&
             frame_.wait.tick == previous.wait.tick && frame_.wait.target == previous.wait.target &&
             frame_.wait.size == previous.wait.size &&
             frame_.picture_generation == previous.picture_generation && !frame_.event_count)) {
            publish(frame_);
            return frame_;
        }
    }
    throw std::runtime_error("Ancient Empires exceeded its handoff limit at one tick");
}

bool Session::save(unsigned record, std::span<std::uint8_t, GAME_SAVE_BYTES> bytes) const
{
    return empires_session_save(run_.get(), record, bytes.data(), bytes.size());
}
}
