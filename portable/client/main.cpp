#include "session.hpp"
#include "storage.hpp"

#include <SDL3/SDL_main.h>
#include <definitive/clock.hpp>
#include <definitive/command_line.hpp>
#include <definitive/sdl_actions.hpp>
#include <definitive/sdl_audio_output.hpp>
#include <definitive/sdl_framebuffer.hpp>
#include <definitive/sdl_host.hpp>
#include <definitive/sdl_paths.hpp>
#include <definitive/settings_menu.hpp>
#include <definitive/touch_placement.hpp>
#include <definitive/touch_stick_draw.hpp>
#include <definitive/virtual_keys.hpp>
#include <definitive/sdl_touch_metrics.hpp>
#include <definitive/bitmap_touch.hpp>
#include <charconv>
#include <iostream>
#ifdef EMPIRES_TOUCH_PROOF
#include <fstream>
#include <map>
#endif

namespace empires {
namespace {
enum Key { up, down, left, right, accept, cancel, use, erase, jump, yes, no, key_count };
using Input = def::sdl::Actions<Key, key_count>;
using Control = Input::Control;
constexpr def::sdl::Directions<Key> directions{left, right, up, down};
constexpr std::array<def::sdl::ActionBinding, key_count> bindings{{
    {"Up", SDL_SCANCODE_UP, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"Down", SDL_SCANCODE_DOWN, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"Left", SDL_SCANCODE_LEFT, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"Right", SDL_SCANCODE_RIGHT, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"Enter", SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_GAMEPAD_BUTTON_WEST},
    {"Escape", SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_EAST},
    {"Use", SDL_SCANCODE_SPACE, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_NORTH},
    {"Backspace", SDL_SCANCODE_BACKSPACE},
    {"Jump", SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_SOUTH},
    {"Yes", SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"No", SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
}};
constexpr std::array<Control, 3> controls{directions, use, jump};
constexpr std::array labels{"Use", "Jump"};
constexpr std::array<std::string_view, 5> key_rows{"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm", " "};
constexpr std::array<std::string_view, 4> key_commands{"Space", "Del", "OK", "Esc"};
constexpr def::PauseReasons focus_pause = 1, system_pause = 2, menu_pause = 4, player_pause = 8;

struct Options {
    const char* assets{}, *saves{}, *legacy{};
    int music = -1, effects = -1, fullscreen = -1;
    unsigned frames = 0;
    bool touch{}, mute{}, help{};
    empires_audio_backend sound = EMPIRES_OPL;
};

unsigned number(std::string_view text, unsigned limit)
{
    unsigned result{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || result > limit)
        throw std::invalid_argument("Invalid number: " + std::string(text));
    return result;
}

Options arguments(int argc, char** argv)
{
    Options result;
    def::cli::Arguments args(argc, argv);
    while (args.more()) {
        const auto arg = args.next();
        if (arg == "--assets") result.assets = args.value();
        else if (arg == "--saves") result.saves = args.value();
        else if (arg == "--config") result.legacy = args.value();
        else if (arg == "--touch") result.touch = true;
        else if (arg == "--mute") result.mute = true;
        else if (arg == "--fullscreen") result.fullscreen = 1;
        else if (arg == "--windowed") result.fullscreen = 0;
        else if (arg == "--music-volume") result.music = int(number(args.value(), 200));
        else if (arg == "--sound-volume") result.effects = int(number(args.value(), 200));
        else if (arg == "--frames") result.frames = number(args.value(), 1'000'000);
        else if (arg == "--speaker") result.sound = EMPIRES_SPEAKER;
        else if (arg == "--tandy") result.sound = EMPIRES_TANDY;
        else if (arg == "--help") result.help = true;
        else throw std::invalid_argument("Unknown option: " + std::string(arg));
    }
    return result;
}

void persist_saves(const Session& game, Saves& saves)
{
    Saves::Payload bytes;
    for (const auto record : {GAME_SAVE_ACTIVE, GAME_SAVE_TRANSFER})
        if (game.save(record, bytes)) saves.put(record, bytes);
}

class Host {
    Settings config_;
    fs::path config_path_;
    def::sdl::Display display_;
    def::Diagnostics stats_;
    def::sdl::Picture picture_{display_.renderer()};
    def::sdl::BitmapOverlay overlay_;
    def::FrameBounds picture_bounds_;
    def::sdl::SoundOutput output_{def::sdl::SoundOutputConfig{{int(pcm_rate), 1}, 2400, 480}};
    def::sdl::Lifecycle life_{output_};
    def::Clock clock_{pit_rate, tick_cycles};
    def::PauseReasons pauses_{};
    def::sdl::Gamepads<> pads_;
    Input input_{bindings, directions};
    std::array<bool, 8> sent_{};
    std::vector<empires_action> actions_;
    def::Menu menu_;
    def::Canvas8 canvas_{&def::font8};
    def::Box safe_, keyboard_area_;
    std::optional<def::TouchLayout> touch_;
    std::span<const empires_target> targets_;
    enum empires_screen screen_ = EMPIRES_TITLE;
    enum empires_screen laid_out_ = EMPIRES_TITLE;
    def::FrameScale scale_ = def::FrameScale::fit;
    std::optional<std::pair<Uint64, unsigned>> dragged_piece_;
    std::optional<std::pair<def::FramePoint, unsigned>> puzzle_drop_;
    bool touch_layout_{}, remove_layout_{}, done_{};
    int minimum_target_ = 36, label_scale_ = 1;
    unsigned frames_{};
#ifdef EMPIRES_TOUCH_PROOF
    unsigned moving_frames_{};
#endif
    Session& game_;
    Saves& saves_;
    bool mute_;

    void tap(empires_action_kind kind, std::uint8_t value = 0)
    {
        actions_.push_back({kind, true, value});
        actions_.push_back({kind, false, value});
    }

    void edges()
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

    void sync_pause()
    {
        output_.pause(pauses_ || mute_);
    }

    void toggle_menu()
    {
        if (menu_.is_open()) menu_.close();
        else menu_.open();
        def::update_pause(pauses_, menu_.is_open() ? pauses_ | menu_pause : pauses_ & ~menu_pause);
        input_.clear();
        edges();
        sync_pause();
    }

    void menu_rows()
    {
        using enum def::MenuRowKind;
        menu_.pages({{"Settings", {
            {value, "Music volume", std::to_string(config_.music) + "%"},
            {value, "Effects volume", std::to_string(config_.effects) + "%"},
            {value, "Fullscreen", config_.fullscreen ? "On" : "Off"},
            {value, "Integer scaling", config_.integer_scale ? "On" : "Off"},
            {value, "Touch controls", config_.touch ? "On" : "Off"},
            {value, "Smooth motion", config_.smooth_motion ? "On" : "Off"},
            {action, "Resume"}, {action, "Quit"}}}});
    }

    void menu_result(def::Menu::Result result)
    {
        using enum def::Menu::Kind;
        if (result.kind == close) { toggle_menu(); return; }
        if (result.kind != adjust && result.kind != activate) return;
        const int change = 10 * result.direction;
        switch (menu_.row()) {
        case 0: config_.music = std::clamp(config_.music + change, 0, 200); break;
        case 1: config_.effects = std::clamp(config_.effects + change, 0, 200); break;
        case 2: if (display_.set_fullscreen(!config_.fullscreen)) config_.fullscreen = !config_.fullscreen; break;
        case 3: config_.integer_scale = !config_.integer_scale; break;
        case 4: config_.touch = !config_.touch; break;
        case 5: config_.smooth_motion = !config_.smooth_motion; break;
        case 6: toggle_menu(); return;
        case 7: done_ = true; return;
        }
        game_.audio.volumes(config_.music, config_.effects);
        config_.store(config_path_);
        menu_rows();
    }

    bool name_entry() const { return screen_ == EMPIRES_NAME_ENTRY; }
    bool chamber_controls() const { return config_.touch && screen_ == EMPIRES_CHAMBER; }

    std::optional<std::size_t> remove_action() const
    {
        const auto button = std::ranges::find(targets_, EMPIRES_REMOVE_SLOT, &empires_target::kind);
        return button == targets_.end() ? std::optional<std::size_t>{} : std::size_t(button - targets_.begin());
    }

    def::Box remove_box() const
    {
        const int width = 8 * 13 * label_scale_ + 16;
        const int picture_right = int(picture_bounds_.x + picture_bounds_.w);
        if (safe_.w - picture_right >= width + 8)
            return {safe_.w - width - 4, safe_.h / 2, width, minimum_target_};
        return {picture_right - width - int(picture_bounds_.w * .12),
                int(picture_bounds_.y + picture_bounds_.h * .20) - minimum_target_ / 2,
                width, minimum_target_};
    }
    def::Box rotate_box() const
    {
        const int right = int(picture_bounds_.x + picture_bounds_.w);
        const int w = std::max(minimum_target_, 48 * label_scale_ + 16);
        if (safe_.w - right >= w + 8)
            return {right + (safe_.w - right - w) / 2, safe_.h / 2, w, minimum_target_};
        return {right - w - 4, int(picture_bounds_.y + picture_bounds_.h) - minimum_target_ - 4,
                w, minimum_target_};
    }

    def::Box keyboard_row(std::size_t row, int columns) const
    {
        const auto row_h = keyboard_area_.h / int(key_rows.size());
        const auto row_w = row == key_rows.size() - 1 ? keyboard_area_.w : keyboard_area_.w * columns / 10;
        return {keyboard_area_.x + (keyboard_area_.w - row_w) / 2,
                keyboard_area_.y + int(row) * row_h, row_w, row_h};
    }

    void key_cell(std::size_t row, int index)
    {
        if (row < key_rows.size() - 1) tap(EMPIRES_TEXT, static_cast<std::uint8_t>(key_rows[row][index]));
        else {
            constexpr std::array actions{EMPIRES_USE, EMPIRES_BACKSPACE, EMPIRES_ACCEPT, EMPIRES_CANCEL};
            tap(actions[index]);
        }
    }

    std::optional<std::size_t> hit_target(int x, int y) const
    {
        if (screen_ == EMPIRES_DIALOG && targets_.size() == 1) return 0;
        const auto point = picture_bounds_.point(320, 200, float(x), float(y));
        if (!point || point->x < 0 || point->y < 0 || point->x >= 320 || point->y >= 200) return {};
        return hit_target(*point);
    }

    std::optional<std::size_t> hit_target(def::FramePoint point) const
    {
        if (point.x < 0 || point.y < 0 || point.x >= 320 || point.y >= 200) return {};
        for (std::size_t i = 0; i < targets_.size(); ++i) {
            const auto& t = targets_[i];
            if (def::Box{t.x, t.y, t.width, t.height}.contains(int(point.x), int(point.y))) return i;
        }
        if (screen_ == EMPIRES_DIALOG && targets_.size() == 2) {
            std::optional<std::size_t> nearest;
            float distance = 9 * 9;
            for (std::size_t i = 0; i < targets_.size(); ++i) {
                const auto& t = targets_[i];
                if (t.kind != EMPIRES_DIALOG_BUTTON) continue;
                const float dx = point.x - std::clamp(point.x, float(t.x), float(t.x + t.width));
                const float dy = point.y - std::clamp(point.y, float(t.y), float(t.y + t.height));
                if (dx * dx + dy * dy < distance) { distance = dx * dx + dy * dy; nearest = i; }
            }
            return nearest;
        }
        return {};
    }

    void choose(std::size_t target)
    {
        if (std::ranges::none_of(actions_, [](auto action) { return action.kind == EMPIRES_TARGET; }))
            actions_.push_back({EMPIRES_TARGET, true, static_cast<std::uint8_t>(target)});
    }

    void pointer(const def::sdl::Pointer& p)
    {
        using def::sdl::Phase;
        if (p.finger && p.phase == Phase::down) config_.touch = true;
        if (menu_.is_open()) {
            if (p.phase == Phase::down) menu_result(menu_.tap(p.x, p.y));
            return;
        }
        if (pauses_) return;
        if (p.phase == Phase::down && remove_box().contains(p.x, p.y)) {
            if (const auto remove = remove_action()) { choose(*remove); return; }
        }
        if (p.phase == Phase::down && config_.touch && screen_ == EMPIRES_PUZZLE && rotate_box().contains(p.x, p.y)) {
            const auto rotate = std::ranges::find(targets_, EMPIRES_ROTATE_PIECE, &empires_target::kind);
            if (rotate != targets_.end()) { choose(std::size_t(rotate - targets_.begin())); return; }
        }
        if (config_.touch && screen_ == EMPIRES_TITLE && p.phase == Phase::down && settings_box().contains(p.x, p.y)) {
            toggle_menu(); return;
        }
        if (config_.touch && name_entry() && p.phase == Phase::down) {
            for (std::size_t row = 0; row < key_rows.size(); ++row) {
                const int columns = int(row == key_rows.size() - 1 ? key_commands.size() : key_rows[row].size());
                if (auto key = def::VirtualKeyGrid(columns, columns).hit(keyboard_row(row, columns), p.x, p.y, 2))
                    key_cell(row, *key);
            }
            return;
        }
        if (dragged_piece_ && dragged_piece_->first == p.id && (p.phase == Phase::cancel || p.phase == Phase::up)) {
            const auto point = picture_bounds_.point(320, 200, float(p.x), float(p.y));
            if (p.phase == Phase::up && point) puzzle_drop_ = {*point, dragged_piece_->second};
            dragged_piece_.reset();
            return;
        }
        if (p.phase == Phase::down)
            if (const auto target = hit_target(p.x, p.y)) {
                if (targets_[*target].kind == EMPIRES_PIECE) dragged_piece_ = {p.id, targets_[*target].item};
                choose(*target);
                return;
            }
        if (screen_ == EMPIRES_OPEN_MENU && p.phase == Phase::down) tap(EMPIRES_CANCEL);
        if (chamber_controls() && touch_) {
            const auto home = def::touch::circle_in(touch_->screen(0));
            input_.pointer(p, *touch_, controls, def::sdl::StickArea{0, def::touch::thumb_side(safe_, home.x), home.radius});
            edges();
        }
    }

    void event(const SDL_Event& e)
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
            if (menu_.is_open() || screen_ == EMPIRES_TITLE) toggle_menu();
            else if (!pauses_) tap(EMPIRES_CANCEL);
            return;
        }
        if ((e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F10 && !e.key.repeat) ||
            (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_START)) {
            toggle_menu();
            return;
        }
        if (menu_.is_open()) {
            std::optional<def::MenuCommand> command;
            if (e.type == SDL_EVENT_KEY_DOWN)
                command = def::menu_key(e.key.scancode, e.key.repeat, bool(e.key.mod & SDL_KMOD_SHIFT));
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                def::PadControl button;
                if (def::sdl::pad_button(SDL_GamepadButton(e.gbutton.button), button))
                    command = def::menu_pad(button, false, true, false);
            }
            if (command) menu_result(menu_.command(*command));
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
                   e.key.scancode >= SDL_SCANCODE_F1 && e.key.scancode <= SDL_SCANCODE_F3 && !e.key.repeat) {
            actions_.push_back({EMPIRES_MENU, e.type == SDL_EVENT_KEY_DOWN,
                                static_cast<std::uint8_t>(e.key.scancode - SDL_SCANCODE_F1 + 1)});
        } else {
            input_.event(e, device);
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat && name_entry() && e.key.scancode == SDL_SCANCODE_BACKSPACE)
                tap(EMPIRES_BACKSPACE);
            edges();
        }
    }

    def::Box settings_box() const
    {
        const int w = 64 * label_scale_ + 16;
        return {safe_.w - w - 4, 4, w, minimum_target_};
    }

    void touch_layout(def::Box screen, def::FrameScale scale)
    {
        const bool remove = remove_action().has_value();
        if (safe_ == screen && touch_ && laid_out_ == screen_ && touch_layout_ == config_.touch &&
            remove_layout_ == remove && scale_ == scale) return;
        laid_out_ = screen_;
        touch_layout_ = config_.touch;
        remove_layout_ = remove;
        scale_ = scale;
        safe_ = screen;
        if (safe_.w <= 0 || safe_.h <= 0) return;
        input_.cancel_pointers();
        edges();
        const double dpi = def::sdl::touch_pixels_per_mm(display_.window());
        const double pitch = dpi > 0 ? dpi : std::max(3.78, screen.h / 150.0);
        minimum_target_ = std::min(int(std::ceil(9 * pitch)), std::max(20, screen.w / 10 - 2));
        label_scale_ = std::max(1, int(std::round(2.8 * pitch / 8.0)));
        def::Box available = screen;
        const int keyboard_height = std::min(screen.h / 2, std::max(screen.h / 3, 5 * (minimum_target_ + 2)));
        if (config_.touch && name_entry()) available.h -= keyboard_height + 6;
        picture_bounds_ = def::project_frame(available, 320, 200, 1, scale, def::FrameAlignment::pixel);
        const int size = std::max(minimum_target_, int(screen.h * .115));
        const int gap = std::max(4, size / 9);
        const int right = int(picture_bounds_.x + picture_bounds_.w);
        const bool beside = screen.w - right >= size + 2 * gap;
        const int x = beside ? (screen.w + right - size) / 2 : right - size - gap;
        // The chamber HUD begins at logical row 162. Keep the whole button above it.
        const int bottom = int(picture_bounds_.y + picture_bounds_.h * (162.0 / 200)) - gap;
        const int side = std::max(size, std::min(screen.w, screen.h) / 6);
        touch_.emplace(screen, std::vector<def::Box>{{gap, bottom - side, side, side},
                           {x, bottom - size, size, size}, {x, bottom - size * 2 - gap, size, size}},
                       std::vector<def::TouchShape>(3, def::TouchShape::round));
        touch_->project(screen, 1);
        const int keyboard_width = std::min(screen.w - 8, std::max(screen.h * 2, 10 * (minimum_target_ + 2)));
        keyboard_area_ = {(screen.w - keyboard_width) / 2, screen.h - keyboard_height - 4,
                          keyboard_width, keyboard_height};
        canvas_.resize(screen.w, screen.h);
    }

    void button(def::Box box, std::string_view label, bool round = false)
    {
        if (round) {
            const auto c = def::touch::circle_in(box);
            def::touch::paint_circle(canvas_, c.x, c.y, c.radius, std::max(1.0, c.radius * .035), 0x70303c4e, 0xaaffffff);
        } else {
            canvas_.fill(box, 0xcb253546);
            canvas_.frame(box, 0xff9fb5c5, std::max(1, label_scale_ / 2));
        }
        const int width = def::Canvas8::text_width(label);
        const int scale = std::max(1, std::min({(box.w - 6) / width, box.h / 14, label_scale_}));
        canvas_.text(box.x + (box.w - scale * width) / 2, box.y + box.h / 2 - 4 * scale,
                     label, 0xffffffff, scale);
    }

    void overlay()
    {
        canvas_.clear();
        if (menu_.is_open()) {
            def::MenuStyle style;
            style.row_height = config_.touch ? minimum_target_ : 16;
            style.touch = config_.touch;
            style.autosize = config_.touch;
            menu_.layout(safe_, style);
            canvas_.paint(menu_.draw(safe_, "Ancient Empires"));
        } else if (remove_action()) {
            button(remove_box(), "Remove player");
        } else if (config_.touch) {
            if (screen_ == EMPIRES_TITLE) button(settings_box(), "Settings");
            if (name_entry()) {
                for (std::size_t row = 0; row < key_rows.size(); ++row) {
                    const bool commands = row == key_rows.size() - 1;
                    const int columns = int(commands ? key_commands.size() : key_rows[row].size());
                    const def::VirtualKeyGrid grid(columns, columns);
                    for (int i = 0; i < columns; ++i)
                        button(grid.cell(keyboard_row(row, columns), i, 2), commands ? key_commands[i] : key_rows[row].substr(i, 1));
                }
            } else if (chamber_controls() && touch_) {
                auto stick = input_.stick_view();
                if (!stick.active && stick.radius == 0) {
                    const auto home = def::touch::circle_in(touch_->screen(0));
                    stick = {false, home.x, home.y, home.x, home.y, home.radius, true};
                }
                canvas_.paint(def::touch::stick_drawing(stick));
                for (std::size_t i = 0; i < labels.size(); ++i) button(touch_->screen(i + 1), labels[i], true);
            } else if (screen_ == EMPIRES_PUZZLE) {
                for (const auto& target : targets_)
                    if (target.kind == EMPIRES_ROTATE_PIECE)
                        button(rotate_box(), "Rotate");
            }
        } else if (pauses_ & player_pause) {
            button({safe_.w / 2 - 48, 4, 96, 26}, "Paused");
        }
        const auto layer = canvas_.publish();
        if (!overlay_.draw(display_.renderer(), safe_.w, safe_.h, layer)) throw std::runtime_error(SDL_GetError());
    }

    void draw_game()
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

    void advance_game(std::uint32_t tick)
    {
#ifdef EMPIRES_TOUCH_PROOF
        const auto& publication = game_.advance(tick, actions_, [&](const auto& f) { inspect(f); });
        if (publication.screen == EMPIRES_CHAMBER && publication.scene && publication.scene->drawable) {
            const auto native = game_.picture(tick, false);
            const auto sampled = game_.picture(tick, true);
            if (!std::ranges::equal(native.xrgb, sampled.xrgb)) ++moving_frames_;
        }
#else
        const auto& publication = game_.advance(tick, actions_);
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

    void frame(std::uint64_t elapsed, bool draw = true)
    {
        if (!pauses_) advance_game(static_cast<std::uint32_t>(clock_.advance_ns(elapsed)));
        if (!draw) return;
        draw_game();
        if (!display_.present()) throw std::runtime_error(SDL_GetError());
        if (frames_ && --frames_ == 0) done_ = true;
    }

#ifdef EMPIRES_TOUCH_PROOF
    std::vector<std::uint32_t> content_;
    std::vector<int> cues_;
    void inspect(const empires_frame& publication);
#endif

public:
    Host(Settings config, fs::path path, Session& game, Saves& saves, const Options& opt)
        : config_(std::move(config)), config_path_(std::move(path)),
          display_("Ancient Empires", 960, 600, 320, 200, true), frames_(opt.frames),
          game_(game), saves_(saves), mute_(opt.mute)
    {
        if (config_.fullscreen && !display_.set_fullscreen(true)) config_.fullscreen = false;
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
        menu_rows();
        game_.audio.volumes(config_.music, config_.effects);
        sync_pause();
    }

    void run()
    {
        def::sdl::run(display_, life_, stats_, [&](const auto& e) { event(e); },
                      [&](auto elapsed) { frame(elapsed); }, [&] { return done_; });
    }
#ifdef EMPIRES_TOUCH_PROOF
    void prove_touch(const fs::path& out);
    void prove_puzzle(const fs::path& out, std::istream& tape, unsigned stop);
#endif
};
}
}

int main(int argc, char** argv)
{
    try {
        using namespace empires;
#ifdef EMPIRES_TOUCH_PROOF
        const auto opt = arguments(1, argv);
        if (argc != 3 && argc != 4) throw std::invalid_argument("Expected ASSETS CAPTURE_DIR [PUZZLE_ACTIONS]");
        def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires touch proof"};
        const fs::path out(argv[2]);
        fs::create_directories(out);
        Saves saves(out / "saves", {});
        std::ifstream tape;
        unsigned seed = 0, stop = 0;
        if (argc == 4) {
            tape.open(argv[3]);
            if (!(tape >> seed >> stop)) throw std::runtime_error("Invalid puzzle tape");
        }
        Session game({argv[1], static_cast<std::uint16_t>(seed), nullptr, nullptr, EMPIRES_SPEAKER, false, true});
        Settings config;
        config.touch = true;
        config.smooth_motion = false;
        Host host(config, out / "empires.json", game, saves, opt);
        if (argc == 4) host.prove_puzzle(out, tape, stop);
        else host.prove_touch(out);
#else
        const auto opt = arguments(argc, argv);
        if (opt.help) {
            std::cout << "empires_definitive [--assets DIR] [--saves DIR] [--config OLD_JSON]\n"
                         "  [--touch] [--fullscreen|--windowed] [--speaker|--tandy] [--mute]\n"
                         "  F10 or gamepad Start opens settings. Pause pauses the game.\n";
            return 0;
        }
        def::sdl::separate_pointer_devices();
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
        SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
        def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires"};
        def::sdl::init_gamepads();
        const auto base = def::sdl::base_path();
        const auto prefs = def::sdl::preferences("Definitive", "Ancient Empires");
        if (prefs.empty()) throw std::runtime_error("Could not find the user preferences directory");
        const auto config_path = prefs / "empires.json";
        Settings config;
        const auto sibling = base.parent_path() / "sdl3" / "empires.json";
        if (fs::exists(config_path)) config.load(config_path);
        else {
            config.load(opt.legacy ? fs::path(opt.legacy) : fs::exists(base / "empires.json") ? base / "empires.json" : sibling);
            config.store(config_path);
        }
        if (opt.assets) config.assets = fs::path(opt.assets);
        if (config.assets.empty()) {
            if (const auto* assets = SDL_getenv("EMPIRES_ASSETS")) config.assets = fs::path(assets);
            else if (fs::exists(base / "AE000.DAT")) config.assets = base;
            else if (fs::exists(base / "assets" / "AE000.DAT")) config.assets = base / "assets";
            else config.assets = "assets";
        }
        const auto previous = config.import_saves.empty() ? config.assets : config.import_saves;
        Saves saves(opt.saves ? fs::path(opt.saves) : prefs / "saves", previous);
        if (opt.fullscreen >= 0) config.fullscreen = opt.fullscreen != 0;
        if (opt.music >= 0) config.music = opt.music;
        if (opt.effects >= 0) config.effects = opt.effects;
        config.touch |= opt.touch || def::sdl::has_touchscreen();
        const auto assets = config.assets.string();
        const empires_session_config start{assets.c_str(), static_cast<std::uint16_t>(SDL_GetTicks()),
            saves.get(GAME_SAVE_ACTIVE), saves.get(GAME_SAVE_TRANSFER), opt.sound, !opt.mute, true};
        Session game(start);
        saves.migrate();
        Host host(config, config_path, game, saves, opt);
        host.run();
#endif
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

#ifdef EMPIRES_TOUCH_PROOF
#include "touch_client_proof.inc"
#endif
