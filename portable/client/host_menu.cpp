#include "host.hpp"

namespace empires {
namespace {
enum Setting { music, effects,
#ifndef __ANDROID__
    fullscreen,
#endif
    scaling,
#ifndef __ANDROID__
    touch,
#endif
    smooth, resume, quit };
}

void Host::sync_pause()
{
    output_.pause(pauses_ || mute_);
}


void Host::toggle_menu()
{
    if (menu_.is_open()) menu_.close();
    else menu_.open();
    def::update_pause(pauses_, menu_.is_open() ? pauses_ | menu_pause : pauses_ & ~menu_pause);
    input_.clear();
    edges();
    sync_pause();
}


void Host::menu_rows()
{
    using enum def::MenuRowKind;
    menu_.pages({{"Settings", {
        {value, "Music volume", std::to_string(config_.music) + "%"},
        {value, "Effects volume", std::to_string(config_.effects) + "%"},
#ifndef __ANDROID__
            {value, "Fullscreen", config_.fullscreen ? "On" : "Off"},
#endif
        {value, "Integer scaling", config_.integer_scale ? "On" : "Off"},
#ifndef __ANDROID__
        {value, "Touch controls", config_.touch ? "On" : "Off"},
#endif
        {value, "Smooth motion", config_.smooth_motion ? "On" : "Off"},
        {action, "Resume"}, {action, "Quit"}}}});
}


void Host::menu_result(def::Menu::Result result)
{
    using enum def::Menu::Kind;
    if (result.kind == close) { toggle_menu(); return; }
    if (result.kind != adjust && result.kind != activate) return;
    const int change = 10 * result.direction;
    switch (menu_.row()) {
    case music: config_.music = std::clamp(config_.music + change, 0, 200); break;
    case effects: config_.effects = std::clamp(config_.effects + change, 0, 200); break;
#ifndef __ANDROID__
    case fullscreen: if (display_.set_fullscreen(!config_.fullscreen)) config_.fullscreen = !config_.fullscreen; break;
#endif
    case scaling: config_.integer_scale = !config_.integer_scale; break;
#ifndef __ANDROID__
    case touch: config_.touch = !config_.touch; break;
#endif
    case smooth: config_.smooth_motion = !config_.smooth_motion; break;
    case resume: toggle_menu(); return;
    case quit: done_ = true; return;
    }
    game_.audio.volumes(config_.music, config_.effects);
    config_.store(config_path_);
    menu_rows();
}

}
