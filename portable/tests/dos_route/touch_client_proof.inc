namespace empires {
namespace {
void Host::inspect(const empires_frame& publication)
{
    if (publication.wait.reason == GAME_WAIT_CONTENT)
        content_.push_back(publication.wait.target);
    for (std::size_t i = 0; i < publication.event_count; ++i)
        if (publication.events[i].kind == EMPIRES_CUE_REQUEST)
            cues_.push_back(publication.events[i].value.cue);
}

void Host::prove_touch(const fs::path& out)
{
    const auto require = [](bool condition, const char* message) {
        if (!condition) throw std::runtime_error(message);
    };
    auto pause = [&](int frames) {
        while (frames-- && !done_) frame(16'666'667, !touch_);
    };
    const auto mark = [&](const char* name) {
        const auto scale = def::FrameScale::fit;
        require(presenter_.draw(game_.picture(), def::Filter::Nearest, scale), "Touch proof render failed");
        overlay();
        require(def::sdl::capture_png(display_.renderer(), out / (std::string(name) + ".png")),
                "Could not capture touch stage");
    };
    const auto send = [&](Uint32 type, def::Box box, SDL_FingerID finger) {
        SDL_Event finger_event{};
        finger_event.type = type;
        finger_event.tfinger.touchID = 207;
        finger_event.tfinger.fingerID = finger;
        finger_event.tfinger.x = (box.x + box.w * 0.5f) / safe_.w;
        finger_event.tfinger.y = (box.y + box.h * 0.5f) / safe_.h;
        event(finger_event);
    };
    const auto touch = [&](def::Box box, int hold = 3) {
        send(SDL_EVENT_FINGER_DOWN, box, 1);
        pause(hold);
        send(SDL_EVENT_FINGER_UP, box, 1);
        pause(2);
    };
    const auto press = [&](std::size_t button, int hold = 3) { touch(touch_->screen(button), hold); };
    const auto sign_in = [&](int index) { touch(keyboard_.cell(keyboard_area_, index, 2)); };
    pause(25);
    mark("01-title");
    for (int attempt = 0; attempt < 30 && !name_entry_; ++attempt) {
        press(3);
        pause(55);
    }
    require(name_entry_, "Touch missed name entry");
    mark("02-name");
    for (const char c : std::string_view("tablet")) sign_in(int(characters.find(c)));
    sign_in(key_chars + 1);
    require(!name_entry_, "Virtual keyboard did not accept the name");
    pause(35);
    press(3);
    pause(80);
    mark("03-map");
    press(3);
    pause(100);
    for (int attempt = 0; attempt < 7 && std::ranges::count(content_, 0x1000u) == 0; ++attempt) {
        press(3);
        pause(75);
    }
    require(std::ranges::count(content_, 0x1000u) > 0, "Touch did not reach the Near East chamber");
    pause(100);
    for (int attempt = 0; attempt < 3 && std::ranges::count(cues_, 12) == 0; ++attempt) {
        press(3);
        pause(45);
        press(2, 20);
        pause(40);
    }
    require(std::ranges::count(cues_, 12) > 0, "The Jump touch button did not trigger a player jump");
    mark("04-chamber");
    const auto home = touch_->screen(0);
    auto moved = home;
    moved.x += home.w / 2;
    send(SDL_EVENT_FINGER_DOWN, home, 2);
    send(SDL_EVENT_FINGER_MOTION, moved, 2);
    pause(32);
    send(SDL_EVENT_FINGER_UP, moved, 2);
    pause(10);
    cues_.clear();
    press(1, 15);
    pause(40);
    require(std::ranges::any_of(cues_, [](int cue) {
        return cue == 0 || cue == 16 || cue == 17 || cue == 20 || cue == 23;
    }), "The Use touch button did not trigger a tool");
    press(4);
    pause(45);
    mark("05-exit-dialog");
    press(5);
    pause(50);
    require(done_, "Touch did not confirm Exit and Save");
    Saves::Payload payload;
    require(game_.save(GAME_SAVE_ACTIVE, payload), "Touch session did not write the active save");
    const auto name = std::string_view(reinterpret_cast<const char*>(payload.data()), payload.size());
    require(name.find("Tablet") != std::string_view::npos, "Touch name was absent from save bytes");
    std::cout << "Virtual sign-in, Near East, Jump, Use, Exit and Save through SDL finger events\n";
}
}
}
