#include "session.hpp"

#include <algorithm>
#include <stdexcept>

namespace empires {
Session::Session(const empires_session_config& config)
    : run_(empires_session_create(&config), empires_session_destroy)
{
    if (!run_)
        throw std::runtime_error("Could not start Ancient Empires");
}

void Session::publish(const empires_frame& frame)
{
    std::array<std::uint32_t, 256> palette;
    for (std::size_t i = 0; i < palette.size(); ++i) {
        const auto* rgb = frame.rgb6 + i * 3;
        palette[i] = def::xrgb(def::rgb6(rgb[0], rgb[1], rgb[2], def::Expansion::RepeatBits));
    }
    std::transform(frame.indices, frame.indices + pixels_.size(), pixels_.begin(),
                   [&](std::uint8_t index) { return palette[index]; });
    ++serial_;
}

const empires_frame& Session::advance(std::uint32_t tick, std::span<const empires_action> actions,
                                      const Publication& inspect)
{
    text_.clear();
    for (unsigned handoff = 0; handoff < 4096; ++handoff) {
        const auto previous = frame_;
        if (!empires_session_advance(run_.get(), tick, actions.data(), actions.size(), &frame_))
            throw std::runtime_error("Could not advance Ancient Empires");
        actions = {};
        if (frame_.status == EMPIRES_ERROR)
            throw std::runtime_error(frame_.error);
        if (inspect)
            inspect(frame_);
        for (std::size_t i = 0; i < frame_.event_count; ++i) {
            const auto& event = frame_.events[i];
            audio.submit(event);
            if (event.kind != EMPIRES_TEXT_RUN)
                continue;
            const auto& run = event.value.text;
            const auto* rgb = frame_.rgb6 + run.palette_index * 3;
            text_.push_back(text(run, def::xrgb(def::rgb6(rgb[0], rgb[1], rgb[2],
                                                      def::Expansion::RepeatBits))));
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
