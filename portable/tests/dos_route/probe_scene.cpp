#include "scene.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void check_scene()
{
    using empires::Scene;
    constexpr int width = 320;
    Scene client;
    std::array<std::uint8_t, width * 200> picture{};
    const std::uint8_t ink[]{0, 7, 4}, under[]{5, 6, 8}, mask[]{1, 0, 1};
    empires_object player{.kind = EMPIRES_EXPLORER, .slot = 16, .generation = 2, .asset = 42,
        .x = 20, .y = 24, .width = 2, .height = 1, .animation = 1, .phase = 5,
        .mirrored = false, .left = 20, .top = 24, .right = 22, .bottom = 25, .pixels = 0, .drawable = true};
    empires_scene scene{.epoch = 1, .tick = 10, .deadline = 20, .picture_generation = 1,
        .revision = 1, .objects = &player, .count = 1, .ink = ink, .under = under,
        .coverage = mask, .drawable = true};
    empires_event cue{.kind = EMPIRES_CUE_REQUEST, .tick = 10, .value = {.cue = 12}, .source_slot = 16};
    empires_frame frame{};
    frame.indices = picture.data();
    frame.picture_generation = 1;
    frame.events = &cue;
    frame.event_count = 1;
    frame.screen = EMPIRES_CHAMBER;
    frame.scene = &scene;
    client.publish(frame);
    require(client.snapshot().objects()[0].role == "explorer" &&
            client.snapshot().objects()[0].animation->cycles == 5, "Named object or phase missing");
    require(client.cues().size() == 1 && client.cues()[0].source == def::VisualId{16, 2} &&
            client.cues()[0].position && client.cues()[0].position->x == 20 &&
            client.cues()[0].position->y == 24, "Cue lost identity or position");
    require(client.sample(frame, 15).empty(), "Scene cut must show the exact picture");

    scene.tick = 20;
    scene.deadline = 40;
    scene.revision = 2;
    player.left = player.x = 40;
    player.right = 42;
    auto* row = picture.data() + 24 * width;
    row[30] = 9;
    row[31] = 3;
    row[40] = 0;
    row[41] = 6;
    client.publish(frame);
    auto smooth = client.sample(frame, 30);
    require(!smooth.empty() && smooth[24 * width + 30] == 0 && smooth[24 * width + 31] == 3 &&
            smooth[24 * width + 40] == 5, "Interpolated sprite, opaque black, or transparent pixel differs");
    require(row[30] == 9 && row[40] == 0 && client.sample(frame, 40).empty(), "Native frame was changed");
    ++frame.picture_generation;
    require(client.sample(frame, 30).empty(), "A different picture reused an old underlay");
    frame.picture_generation = scene.picture_generation;
    frame.screen = EMPIRES_DIALOG;
    client.publish(frame);
    require(client.sample(frame, 30).empty(), "A dialog moved scene pixels");
    frame.screen = EMPIRES_CHAMBER;
    ++scene.epoch;
    ++scene.revision;
    client.publish(frame);
    require(client.sample(frame, 30).empty(), "A chamber inherited a motion path");

    empires_object beam{.kind = EMPIRES_BEAM, .slot = 8192, .generation = 0, .asset = 4,
        .x = 50, .y = 24, .width = 1, .height = 1, .animation = 6, .phase = 0, .mirrored = false,
        .left = 50, .top = 24, .right = 51, .bottom = 25, .pixels = 2, .drawable = true};
    scene.objects = &beam;
    ++scene.revision;
    row[50] = 4;
    client.publish(frame);
    smooth = client.sample(frame, 30);
    require(!smooth.empty() && smooth[24 * width + 50] == 8 && row[50] == 4 &&
            client.sample(frame, 40).empty(), "The beam head must reveal in turn order");
}
}

int main()
{
    try { check_scene(); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    return 0;
}
