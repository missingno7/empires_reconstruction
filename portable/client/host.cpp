#include "host.hpp"

namespace empires {
void persist_saves(const Session& game, Saves& saves)
{
    Saves::Payload bytes;
    for (const auto record : {GAME_SAVE_ACTIVE, GAME_SAVE_TRANSFER})
        if (game.save(record, bytes)) saves.put(record, bytes);
}


void Host::tap(empires_action_kind kind, std::uint8_t value)
{
    actions_.push_back({kind, true, value});
    actions_.push_back({kind, false, value});
}


void Host::edges()
{
    for (std::size_t i = 0; i < sent_.size(); ++i) {
        const bool held = input_.held(static_cast<Key>(i)) || (i == up && input_.held(jump));
        if (sent_[i] != held) actions_.push_back({static_cast<empires_action_kind>(i), held, 0});
        sent_[i] = held;
    }
    if (input_.pressed(yes)) tap(EMPIRES_TEXT, 'y');
    if (input_.pressed(no)) tap(EMPIRES_TEXT, 'n');
    input_.consume();
}

void Host::sync_pause()
{
    output_.pause(pauses_ || mute_);
}

void Host::setting_changed(const empires_setting_change& change)
{
    if (change.name == EMPIRES_FULLSCREEN && !display_.set_fullscreen(change.value != 0)) {
        std::cerr << "Could not change fullscreen. " << SDL_GetError() << '\n';
        return;
    }
    config_.apply(change);
    if (change.phase == EMPIRES_KEEP) {
        Settings saved;
        saved.load(config_path_);
        saved.apply(change);
        saved.store(config_path_);
    }
}

void Host::event(const SDL_Event& e)
{
    const auto type = def::sdl::app_event(e.type);
    if (type == def::sdl::AppEvent::quit) { done_ = true; return; }
    const auto lifecycle = def::sdl::Lifecycle::transition(type, pauses_, focus_pause, system_pause);
    if (lifecycle.release_input) {
        dragged_piece_.reset();
        puzzle_drop_.reset();
        input_.clear();
        edges();
    }
    if (lifecycle.redraw) { picture_.invalidate(); overlay_.invalidate(); sync_pause(); }
    if (const auto p = def::sdl::pointer(display_.renderer(), e)) { pointer(*p); return; }
    const int device = pads_.route(e);
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat) {
#ifdef __ANDROID__
        if (screen_ == EMPIRES_TITLE) done_ = true;
        else
#endif
        if (!pauses_) tap(EMPIRES_CANCEL);
        return;
    }
    if ((e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F10 && !e.key.repeat) ||
        (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_START)) {
        if (!pauses_ && std::ranges::any_of(targets_, [](const auto& target) {
            return target.kind == EMPIRES_MENU_TAB && target.item == 2;
        })) tap(EMPIRES_MENU, 3);
        return;
    }
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.scancode == SDL_SCANCODE_PAUSE) {
        def::update_pause(pauses_, pauses_ ^ player_pause);
        input_.clear();
        edges();
        sync_pause();
        return;
    }
    if (pauses_) return;
    if (e.type == SDL_EVENT_TEXT_INPUT) {
        for (const unsigned char c : std::string_view(e.text.text))
            if (c >= 32 && c <= 126 && c != ' ') tap(EMPIRES_TEXT, c);
#ifdef __ANDROID__
    } else if (e.type == SDL_EVENT_KEY_DOWN && !SDL_TextInputActive(display_.window()) &&
               e.key.key >= 33 && e.key.key <= 126 && !(e.key.mod & SDL_KMOD_CTRL)) {
        tap(EMPIRES_TEXT, static_cast<std::uint8_t>(e.key.key));
#endif
    } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
               (e.key.mod & SDL_KMOD_CTRL) && e.key.scancode == SDL_SCANCODE_R) {
        tap(EMPIRES_TEXT, 18);
    } else if ((e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) &&
               e.key.scancode >= SDL_SCANCODE_F1 && e.key.scancode <= SDL_SCANCODE_F4 && !e.key.repeat &&
               (e.key.scancode != SDL_SCANCODE_F4 || config_.debug)) {
        actions_.push_back({EMPIRES_MENU, e.type == SDL_EVENT_KEY_DOWN,
                            static_cast<std::uint8_t>(e.key.scancode - SDL_SCANCODE_F1 + 1)});
    } else {
        input_.event(e, device);
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat && name_entry() && e.key.scancode == SDL_SCANCODE_BACKSPACE)
            tap(EMPIRES_BACKSPACE);
        edges();
    }
}


void Host::draw_game()
{
    int w{}, h{};
    const auto renderer = display_.renderer();
    if (!SDL_GetCurrentRenderOutputSize(renderer, &w, &h) || w <= 0 || h <= 0) return;
    touch_layout({0, 0, w, h}, config_.integer_scale ? def::FrameScale::integer : def::FrameScale::fit);
    const auto frame = game_.picture(double(clock_.target()) + clock_.fraction(), config_.smooth_motion);
    picture_.upload_xrgb(frame.width, frame.height, frame.xrgb, def::Filter::Nearest, false, frame.serial);
    const SDL_FRect destination{picture_bounds_.x, picture_bounds_.y, picture_bounds_.w, picture_bounds_.h};
    if (!SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) || !SDL_RenderClear(renderer) ||
        !SDL_RenderTexture(renderer, picture_.get(), nullptr, &destination)) throw std::runtime_error(SDL_GetError());
    overlay();
}


void Host::advance_game(std::uint32_t tick)
{
    const auto observe = [&](const empires_frame& frame) {
        for (std::size_t i = 0; i < frame.event_count; ++i)
            if (frame.events[i].kind == EMPIRES_SETTING_CHANGE)
                setting_changed(frame.events[i].value.setting);
#ifdef EMPIRES_TOUCH_PROOF
        inspect(frame);
#endif
    };
    const auto& publication = game_.advance(tick, actions_, observe);
#ifdef EMPIRES_TOUCH_PROOF
    if (publication.screen == EMPIRES_CHAMBER && publication.scene && publication.scene->drawable) {
        const auto native = game_.picture(tick, false);
        const auto sampled = game_.picture(tick, true);
        if (!std::ranges::equal(native.xrgb, sampled.xrgb)) ++moving_frames_;
    }
#endif
    actions_.clear();
    if (screen_ != publication.screen) {
        input_.cancel_pointers();
        edges();
        dragged_piece_.reset();
        puzzle_drop_.reset();
        screen_ = publication.screen;
    }
    targets_ = {publication.targets, publication.target_count};
    if (puzzle_drop_) {
        const auto [point, from] = *puzzle_drop_;
        if (const auto target = hit_target(point); target && targets_[*target].kind == EMPIRES_PIECE &&
            targets_[*target].item != from) choose(*target);
        puzzle_drop_.reset();
    }
    if (!mute_ && !output_.push(game_.audio.render(publication.wait.tick)) && output_.available())
        throw std::runtime_error(SDL_GetError());
    persist_saves(game_, saves_);
    done_ = publication.status == EMPIRES_FINISHED;
}


void Host::frame(std::uint64_t elapsed, bool draw)
{
    if (!pauses_) advance_game(static_cast<std::uint32_t>(clock_.advance_ns(elapsed)));
    if (!draw) return;
    draw_game();
    if (!display_.present()) throw std::runtime_error(SDL_GetError());
    if (frames_ && --frames_ == 0) done_ = true;
}


Host::Host(Settings config, fs::path path, Session& game, Saves& saves, const Options& opt)
    : config_(std::move(config)), config_path_(std::move(path)),
      display_("Ancient Empires", 960, 600, 320, 200, true), frames_(opt.frames),
      game_(game), saves_(saves), mute_(opt.mute)
{
#ifndef __ANDROID__
    if (config_.fullscreen && !display_.set_fullscreen(true)) config_.fullscreen = false;
#endif
    def::sdl::enumerate_gamepads([&](auto id) { pads_.connect(id); });
    // The Android game uses its own keyboard, so the activity never
    // requests an IME or its insets while following the import picker.
#ifdef __ANDROID__
    if (!SDL_HasScreenKeyboardSupport())
#endif
    {
        const auto text_input = SDL_CreateProperties();
        SDL_SetBooleanProperty(text_input, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
        SDL_SetBooleanProperty(text_input, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
        SDL_StartTextInputWithProperties(display_.window(), text_input);
        SDL_DestroyProperties(text_input);
    }
    game_.audio.volumes(config_.music, config_.effects);
    sync_pause();
}


void Host::run()
{
    def::sdl::run(display_, life_, stats_, [&](const auto& e) { event(e); },
                  [&](auto elapsed) { frame(elapsed); }, [&] { return done_; });
}
}
