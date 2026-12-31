#pragma once
#include "session.hpp"
#include "storage.hpp"

#include "options.hpp"
#include <definitive/clock.hpp>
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
#include <iostream>

namespace empires {
enum Key { up, down, left, right, accept, cancel, use, erase, jump, yes, no, key_count };
using Input = def::sdl::Actions<Key, key_count>;
using Control = Input::Control;
inline constexpr def::sdl::Directions<Key> directions{left, right, up, down};
inline constexpr std::array<def::sdl::ActionBinding, key_count> bindings{{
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
inline constexpr std::array<Control, 3> controls{directions, use, jump};
inline constexpr std::array labels{"Use", "Jump"};
inline constexpr std::array<std::string_view, 5> key_rows{"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm", " "};
inline constexpr std::array<std::string_view, 4> key_commands{"Space", "Del", "OK", "Esc"};
inline constexpr def::PauseReasons focus_pause = 1, system_pause = 2, menu_pause = 4, player_pause = 8;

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

    bool name_entry() const { return screen_ == EMPIRES_NAME_ENTRY; }
    bool chamber_controls() const { return config_.touch && screen_ == EMPIRES_CHAMBER; }

    void tap(empires_action_kind kind, std::uint8_t value = 0);
    void edges();
    void event(const SDL_Event& e);
    void draw_game();
    void advance_game(std::uint32_t tick);
    void frame(std::uint64_t elapsed, bool draw = true);
    void sync_pause();
    void toggle_menu();
    void menu_rows();
    void menu_result(def::Menu::Result result);
    std::optional<std::size_t> remove_action() const;
    void key_cell(std::size_t row, int index);
    std::optional<std::size_t> hit_target(int x, int y) const;
    std::optional<std::size_t> hit_target(def::FramePoint point) const;
    void choose(std::size_t target);
    void pointer(const def::sdl::Pointer& p);
    def::Box remove_box() const;
    def::Box rotate_box() const;
    def::Box keyboard_row(std::size_t row, int columns) const;
    def::Box settings_box() const;
    void touch_layout(def::Box screen, def::FrameScale scale);
    void button(def::Box box, std::string_view label, bool round = false);
    void overlay();
#ifdef EMPIRES_TOUCH_PROOF
    std::vector<std::uint32_t> content_;
    std::vector<int> cues_;
    void inspect(const empires_frame& publication);
#endif

public:
    Host(Settings config, fs::path path, Session& game, Saves& saves, const Options& opt);
    void run();
#ifdef EMPIRES_TOUCH_PROOF
    void prove_touch(const fs::path& out);
    void prove_puzzle(const fs::path& out, std::istream& tape, unsigned stop);
#endif
};
}
