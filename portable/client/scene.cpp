#include "scene.hpp"

#include <array>
#include <ranges>

namespace empires {
namespace {
constexpr int width = 320, height = 200;
constexpr std::array roles{"explorer", "intro-sprite", "actor", "moving-platform", "projectile",
    "light-beam", "artifact", "switch", "puzzle-piece", "hud-part"};

bool can_draw(const empires_frame& frame)
{
    return frame.scene && frame.scene->drawable &&
           frame.scene->picture_generation == frame.picture_generation &&
           (frame.screen == EMPIRES_TITLE || frame.screen == EMPIRES_CHAMBER);
}

def::VisualId id(const empires_object& object) { return {object.slot, object.generation}; }
}

void Scene::publish(const empires_frame& frame)
{
    if (!frame.scene) return;
    const auto& scene = *frame.scene;
    std::vector<def::VisualObject> objects, moving;
    for (const auto& source : std::span(scene.objects, scene.count)) {
        def::VisualObject object{.id = id(source), .asset = source.asset,
            .size = {double(source.width), double(source.height)},
            .position = {double(source.x), double(source.y)}, .parent = {},
            .animation = def::AnimationPhase{source.animation, double(source.phase), source.generation},
            .role = roles.at(source.kind), .authored = source.slot / 16, .mirrored = source.mirrored};
        if (source.drawable && can_draw(frame)) {
            if (const auto* old = motion_.current().find(object.id))
                object.discontinuity = std::abs(old->position.x - object.position.x) > 48 ||
                                       std::abs(old->position.y - object.position.y) > 48;
            moving.push_back(object);
        }
        objects.push_back(object);
    }

    def::SceneSnapshot next(scene.epoch, {}, std::move(objects));
    for (const auto& event : std::span(frame.events, frame.event_count)) {
        if (event.kind != EMPIRES_CUE_REQUEST) continue;
        std::optional<def::VisualId> source;
        const def::SceneSnapshot* origin = nullptr;
        if (event.source_slot) {
            source = def::VisualId{event.source_slot, 0};
            for (const auto* snapshot : {&next, &snapshot_}) {
                if (snapshot->epoch() != scene.epoch) continue;
                const auto found = std::ranges::find(snapshot->objects(), event.source_slot,
                    [](const def::VisualObject& object) { return object.id.slot; });
                if (found != snapshot->objects().end()) {
                    source = found->id;
                    origin = snapshot;
                    break;
                }
            }
        }
        def::SoundEmitter emitter;
        emitter.start(origin, source);
        cues_.push_back({event.tick, event.value.cue, scene.epoch, source, emitter.position()});
    }
    snapshot_ = std::move(next);

    if (!can_draw(frame)) {
        if (frame.screen != EMPIRES_TITLE && frame.screen != EMPIRES_CHAMBER) {
            revision_.reset();
            motion_.reset();
            beam_ = {};
            previous_beam_ = {};
        }
        return;
    }
    if (revision_ == scene.revision) return;
    previous_beam_ = motion_.current().epoch() == scene.epoch ? beam_ : decltype(beam_){};
    beam_ = {};
    for (const auto& source : std::span(scene.objects, scene.count))
        if (source.drawable && source.kind == EMPIRES_BEAM)
            beam_.at(source.phase) = {source.x, source.y, scene.ink[source.pixels], true};
    revision_ = scene.revision;
    const double interval = scene.deadline > scene.tick ? scene.deadline - scene.tick : 0;
    motion_.publish(def::SceneSnapshot(scene.epoch, {}, std::move(moving)), scene.tick, 0,
                    [interval](const auto& object) { return object.role == "light-beam" ? 0 : interval; });
}

std::span<const std::uint8_t> Scene::sample(const empires_frame& frame, double tick)
{
    if (!can_draw(frame) || revision_ != frame.scene->revision) return {};
    const auto& scene = *frame.scene;
    const auto sampled = motion_.sample(tick);
    struct Move { const empires_object* object; int x, y; bool hidden; };
    std::vector<Move> moves;
    std::size_t coverage = 0;
    bool displaced = false;
    const double progress = scene.deadline > scene.tick
        ? std::clamp((tick - scene.tick) / (scene.deadline - scene.tick), 0.0, 1.0) : 1.0;
    for (const auto& object : std::span(scene.objects, scene.count)) {
        if (!object.drawable) continue;
        const auto& pose = sampled.objects.at(moves.size()).position;
        const int x = int(std::lround(pose.x)) - object.x;
        const int y = int(std::lround(pose.y)) - object.y;
        // The DOS update advances eight points in one turn. Show them in
        // trail order rather than sliding the plotted points off the ray.
        const bool hidden = object.kind == EMPIRES_BEAM && object.phase < 8 &&
                            7 - object.phase >= progress * 8;
        displaced |= x != 0 || y != 0 || hidden;
        moves.push_back({&object, x, y, hidden});
        coverage = object.pixels + std::size_t(object.right - object.left) * (object.bottom - object.top);
    }
    if (!displaced) return {};
    indices_.assign(frame.indices, frame.indices + width * height);
    visible_.assign(coverage, 0);

    // Undo in draw order reversed. Leave pixels that later static draws
    // replaced in place, including the menu and HUD.
    for (const auto& move : moves | std::views::reverse) {
        const auto& object = *move.object;
        std::size_t i = object.pixels;
        for (int y = object.top; y < object.bottom; ++y)
            for (int x = object.left; x < object.right; ++x, ++i) {
                auto& index = indices_[y * width + x];
                if (!scene.coverage[i] || index != scene.ink[i]) continue;
                visible_[i] = 1;
                index = scene.under[i];
            }
    }
    const bool chamber = frame.screen == EMPIRES_CHAMBER;
    for (int age = 23; age >= 16; --age) {
        const auto& point = previous_beam_[age];
        if (chamber && point.present && beam_[age].present && 23 - age >= progress * 8)
            indices_[point.y * width + point.x] = point.ink;
    }
    for (const auto& move : moves) {
        if (move.hidden) continue;
        const auto& object = *move.object;
        std::size_t i = object.pixels;
        for (int y = object.top; y < object.bottom; ++y)
            for (int x = object.left; x < object.right; ++x, ++i) {
                const int dx = x + move.x, dy = y + move.y;
                if (!visible_[i] || dx < (chamber ? 8 : 0) || dx >= (chamber ? 312 : width) ||
                    dy < (chamber ? 16 : 0) || dy >= (chamber ? 160 : height)) continue;
                indices_[dy * width + dx] = scene.ink[i];
            }
    }
    return indices_;
}
}
