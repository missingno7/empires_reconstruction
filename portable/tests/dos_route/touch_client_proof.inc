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

void Host::prove_puzzle(const fs::path& out, std::istream& tape, unsigned stop)
{
    std::multimap<unsigned, empires_action> replay;
    unsigned tick{}, kind{}, pressed{}, value{};
    while (tape >> tick >> kind >> pressed >> value)
        replay.emplace(tick, empires_action{static_cast<empires_action_kind>(kind), pressed != 0,
                                           static_cast<std::uint8_t>(value)});
    for (tick = 0; tick <= stop && !done_; ++tick) {
        const auto [first, last] = replay.equal_range(tick);
        for (auto action = first; action != last; ++action) actions_.push_back(action->second);
        advance_game(tick);
        if (screen_ == EMPIRES_PUZZLE && std::ranges::any_of(targets_, [](auto t) { return t.kind == EMPIRES_PIECE; })) break;
    }
    if (screen_ != EMPIRES_PUZZLE) throw std::runtime_error("Puzzle tape did not reach the grid");
    for (const int width : {720, 1000}) {
        display_.set_window_size(width, 450);
        draw_game();
        if (!def::sdl::capture_png(display_.renderer(), out / (std::to_string(width) + "-08-puzzle.png")))
            throw std::runtime_error("Could not capture the puzzle");
    }
    auto finger = [&](Uint32 type, const empires_target& t) {
        SDL_Event e{};
        e.type = type;
        e.tfinger.touchID = 207;
        e.tfinger.fingerID = 1;
        e.tfinger.x = (picture_bounds_.x + picture_bounds_.w * (t.x + t.width * .5f) / 320) / safe_.w;
        e.tfinger.y = (picture_bounds_.y + picture_bounds_.h * (t.y + t.height * .5f) / 200) / safe_.h;
        event(e);
    };
    cues_.clear();
    const auto piece = std::ranges::find_if(targets_, [](auto t) { return t.kind == EMPIRES_PIECE; });
    finger(SDL_EVENT_FINGER_DOWN, *piece);
    advance_game(++tick);
    const auto cell = std::ranges::find_if(targets_, [](auto t) { return t.kind == EMPIRES_PIECE && t.item % 6 >= 3; });
    if (cell == targets_.end()) throw std::runtime_error("Puzzle did not publish the empty destination cells");
    finger(SDL_EVENT_FINGER_UP, *cell);
    advance_game(++tick);
    advance_game(++tick);
    if (std::ranges::count(cues_, 14) != 1 || std::ranges::count(cues_, 26) != 1)
        throw std::runtime_error("Puzzle drag did not run the original pickup and placement actions");
}

void Host::prove_touch(const fs::path& out)
{
    const auto require = [](bool condition, const char* message) {
        if (!condition) throw std::runtime_error(message);
    };
    const auto step = [&](int frames) {
        while (frames-- && !done_) frame(16'666'667, false);
        touch_layout(safe_, def::FrameScale::fit);
    };
    const auto mark = [&](const char* name) {
        int height = 450;
        for (const int width : {720, 1000}) {
            display_.set_window_size(width, height);
            draw_game();
            require(def::sdl::capture_png(display_.renderer(), out / (std::to_string(width) + '-' + name + ".png")),
                    "Could not capture touch stage");
        }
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
        step(hold);
        send(SDL_EVENT_FINGER_UP, box, 1);
        step(2);
    };
    const auto click = [&](empires_target_kind kind, int item = 0) {
        const auto found = std::ranges::find_if(targets_, [&](auto t) { return t.kind == kind && t.item == item; });
        require(found != targets_.end(), "Expected touch target was not published");
        if (kind == EMPIRES_REMOVE_SLOT) { touch(remove_box()); return; }
        const auto x = picture_bounds_.x + picture_bounds_.w * (found->x + found->width * .5f) / 320;
        const auto y = picture_bounds_.y + picture_bounds_.h * (found->y + found->height * .5f) / 200;
        touch({int(x), int(y), 1, 1});
    };
    const auto key = [&](std::size_t row, int column) {
        const int n = int(row == key_rows.size() - 1 ? key_commands.size() : key_rows[row].size());
        touch(def::VirtualKeyGrid(n, n).cell(keyboard_row(row, n), column, 2));
    };
    step(30);
    mark("01-title");
    for (int attempt = 0; attempt < 30 && screen_ == EMPIRES_TITLE; ++attempt) {
        click(EMPIRES_CONTINUE);
        step(55);
    }
    step(100);
    require(screen_ == EMPIRES_SIGN_IN, "Touch missed sign-in");
    mark("02-sign-in");
    click(EMPIRES_REMOVE_SLOT);
    click(EMPIRES_SLOT);
    click(EMPIRES_DIALOG_BUTTON, 1);
    step(45);
    click(EMPIRES_NEW_SLOT, 9);
    require(name_entry(), "Touch missed name entry");
    mark("03-name");
    for (const char c : std::string_view("tablet")) {
        for (std::size_t row = 0; row < key_rows.size() - 1; ++row)
            if (const auto index = key_rows[row].find(c); index != std::string_view::npos) key(row, int(index));
    }
    key(4, 2);
    step(40);
    click(EMPIRES_DIALOG_BUTTON);
    step(90);
    require(screen_ == EMPIRES_MAP, "Touch missed the map");
    mark("04-map");
    click(EMPIRES_CAVERN);
    step(100);
    require(std::ranges::count(content_, 0x1000u) > 0, "Touch did not reach Near East");
    require(screen_ == EMPIRES_DIALOG, "Expected the first chamber tutorial");
    mark("05-dialog");
    for (int i = 0; i < 4 && screen_ == EMPIRES_DIALOG; ++i) {
        click(EMPIRES_CONTINUE);
        step(40);
    }
    require(screen_ == EMPIRES_CHAMBER, "Touch did not dismiss the tutorial");
    mark("06-chamber");
    click(EMPIRES_MENU_TAB, 2);
    require(screen_ == EMPIRES_OPEN_MENU, "Menu bar did not open Options");
    mark("07-menu");
    touch({int(picture_bounds_.x + picture_bounds_.w / 2), int(picture_bounds_.y + picture_bounds_.h - 3), 1, 1});
    const auto home = touch_->screen(0);
    const def::Box thumb{home.x + home.w / 2 + 8, home.y + home.h / 2 - 16, 1, 1};
    send(SDL_EVENT_FINGER_DOWN, thumb, 2);
    const auto stick = input_.stick_view();
    require(stick.active && std::abs(stick.x - thumb.x) <= 1 && std::abs(stick.y - thumb.y) <= 1,
            "The stick did not plant at the contact");
    const def::Box moved{thumb.x + home.w / 2, thumb.y, 1, 1};
    send(SDL_EVENT_FINGER_MOTION, moved, 2);
    require(input_.held(right), "The floating stick did not steer right");
    step(3);
    send(SDL_EVENT_FINGER_UP, moved, 2);
    require(!input_.held(right), "The floating stick held direction after release");
    step(4);
    click(EMPIRES_HUD_TOOL);
    step(30);
    touch(touch_->screen(2), 20);
    step(35);
    require(std::ranges::count(cues_, 12) > 0, "The Jump touch button did not trigger a player jump");
    cues_.clear();
    touch(touch_->screen(1), 15);
    step(40);
    require(std::ranges::any_of(cues_, [](int cue) { return cue == 0 || cue == 16 || cue == 17 || cue == 20 || cue == 23; }),
            "The Use touch button did not trigger a tool");
    click(EMPIRES_MENU_TAB, 1);
    const auto exit_row = std::find_if(targets_.rbegin(), targets_.rend(), [](auto t) { return t.kind == EMPIRES_MENU_ROW; });
    require(exit_row != targets_.rend(), "File menu rows were not published");
    click(EMPIRES_MENU_ROW, exit_row->item);
    step(12);
    require(screen_ == EMPIRES_DIALOG, "File menu did not open the exit dialog");
    click(EMPIRES_DIALOG_BUTTON, 1);
    step(50);
    require(done_, "Touch did not confirm Exit and Save");
    Saves::Payload payload;
    require(game_.save(GAME_SAVE_ACTIVE, payload), "Touch session did not write the active save");
    const auto name = std::string_view(reinterpret_cast<const char*>(payload.data()), payload.size());
    require(name.find("Tablet") != std::string_view::npos, "Touch name was absent from save bytes");
    std::cout << "Touch slot removal, sign-in, map, menu, Jump, Use, Exit and Save\n";
}
}
}
