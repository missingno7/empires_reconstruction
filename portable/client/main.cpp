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
#include <charconv>
#include <iostream>
#ifdef EMPIRES_TOUCH_PROOF
#include <fstream>
#endif

namespace empires {
namespace {
enum Key { up, down, left, right, accept, cancel, use, erase, jump, yes, no, rotate, key_count };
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
    {"Rotate", SDL_SCANCODE_UNKNOWN},
}};
constexpr std::array<Control, 8> controls{directions, use, jump, accept, cancel, yes, no, rotate};
constexpr std::array labels{"Use", "Jump", "Enter", "Esc", "Yes", "No", "Rotate"};
constexpr std::string_view characters = "abcdefghijklmnopqrstuvwxyz0123456789 ";
constexpr int key_chars = int(characters.size());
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
    def::sdl::FramePresenter presenter_{display_.renderer(), def::FrameAlignment::pixel, &stats_};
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
    def::VirtualKeyGrid keyboard_{key_chars + 3, 10};
    def::Box safe_, keyboard_area_;
    std::optional<def::TouchLayout> touch_;
    bool name_entry_{}, done_{};
    unsigned frames_{};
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
        if (input_.pressed(rotate)) tap(EMPIRES_TEXT, 'f');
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
        case 5: toggle_menu(); return;
        case 6: done_ = true; return;
        }
        game_.audio.volumes(config_.music, config_.effects);
        config_.store(config_path_);
        menu_rows();
    }

    void key_cell(int index)
    {
        if (index < key_chars) tap(EMPIRES_TEXT, static_cast<std::uint8_t>(characters[index]));
        else tap(index == key_chars ? EMPIRES_BACKSPACE : index == key_chars + 1 ? EMPIRES_ACCEPT : EMPIRES_CANCEL);
    }

    void pointer(const def::sdl::Pointer& p)
    {
        using def::sdl::Phase;
        if (p.finger && p.phase == Phase::down) config_.touch = true;
        if (menu_.is_open()) {
            if (p.phase == Phase::down) menu_result(menu_.tap(p.x, p.y));
        } else if (config_.touch && p.phase == Phase::down && settings_box().contains(p.x, p.y)) {
            toggle_menu();
        } else if (config_.touch && name_entry_) {
            if (p.phase == Phase::down)
                if (const auto cell = keyboard_.hit(keyboard_area_, p.x, p.y, 2)) key_cell(*cell);
        } else if (config_.touch && touch_) {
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
        if (lifecycle.release_input) { input_.clear(); edges(); }
        if (lifecycle.redraw) { presenter_.invalidate(); sync_pause(); }
        if (const auto p = def::sdl::pointer(display_.renderer(), e)) { pointer(*p); return; }
        const int device = pads_.route(e);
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
        } else if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
                   (e.key.mod & SDL_KMOD_CTRL) && e.key.scancode == SDL_SCANCODE_R) {
            tap(EMPIRES_TEXT, 18);
        } else if ((e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) &&
                   e.key.scancode >= SDL_SCANCODE_F1 && e.key.scancode <= SDL_SCANCODE_F9 && !e.key.repeat) {
            actions_.push_back({EMPIRES_MENU, e.type == SDL_EVENT_KEY_DOWN,
                                static_cast<std::uint8_t>(e.key.scancode - SDL_SCANCODE_F1 + 1)});
        } else {
            input_.event(e, device);
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.repeat && name_entry_ && e.key.scancode == SDL_SCANCODE_BACKSPACE)
                tap(EMPIRES_BACKSPACE);
            edges();
        }
    }

    def::Box settings_box() const { return {safe_.w - 96, 4, 92, 26}; }

    void touch_layout(def::Box screen, def::FrameScale scale)
    {
        if (safe_ == screen && touch_) return;
        safe_ = screen;
        if (safe_.w <= 0 || safe_.h <= 0) return;
        input_.cancel_pointers();
        edges();
        const auto picture = def::fit_frame(screen, 320, 200, 1, scale);
        constexpr std::array size{.17f, .20f, .16f, .16f, .16f, .16f, .16f};
        auto boxes = def::touch::thumb_controls(screen, picture, size);
        const int side = std::min(screen.w, screen.h) / 4;
        boxes.insert(boxes.begin(), {8, screen.h - side - 8, side, side});
        touch_.emplace(screen, std::move(boxes));
        touch_->project(screen, 1);
        const int keyboard_height = std::min(screen.h / 2, screen.w / 3);
        keyboard_area_ = {4, screen.h - keyboard_height - 4, screen.w - 8, keyboard_height};
        canvas_.resize(screen.w, screen.h);
    }

    void button(def::Box box, std::string_view label)
    {
        canvas_.fill(box, 0x95253546);
        canvas_.frame(box, 0xff9fb5c5);
        const int width = def::Canvas8::text_width(label);
        const int scale = std::clamp(std::min((box.w - 6) / width, box.h / 16), 1, 2);
        canvas_.text(box.x + (box.w - scale * width) / 2, box.y + box.h / 2 - 4 * scale,
                     label, 0xffffffff, scale);
    }

    void overlay()
    {
        canvas_.clear();
        if (menu_.is_open()) {
            def::MenuStyle style;
            style.row_height = config_.touch ? 22 : 16;
            style.touch = config_.touch;
            if (style.touch) style.pixels_per_mm = def::sdl::touch_pixels_per_mm(display_.window());
            menu_.layout(safe_, style);
            canvas_.paint(menu_.draw(safe_, "Ancient Empires"));
        } else if (config_.touch) {
            button(settings_box(), "Settings");
            if (name_entry_) {
                for (int i = 0; i < keyboard_.count(); ++i) {
                    const auto label = i < key_chars ? characters.substr(i, 1) :
                        i == key_chars ? "Del" : i == key_chars + 1 ? "OK" : "Esc";
                    button(keyboard_.cell(keyboard_area_, i, 2), label == " " ? "Space" : label);
                }
            } else if (touch_) {
                auto stick = input_.stick_view();
                if (!stick.active && stick.radius == 0) {
                    const auto home = def::touch::circle_in(touch_->screen(0));
                    stick = {false, home.x, home.y, home.x, home.y, home.radius, true};
                }
                canvas_.paint(def::touch::stick_drawing(stick));
                for (std::size_t i = 0; i < labels.size(); ++i) button(touch_->screen(i + 1), labels[i]);
            }
        } else if (pauses_ & player_pause) {
            button({safe_.w / 2 - 48, 4, 96, 26}, "Paused");
        }
        const auto layer = canvas_.publish();
        if (!presenter_.bitmap(&layer)) throw std::runtime_error(SDL_GetError());
    }

    void frame(std::uint64_t elapsed, bool draw = true)
    {
        if (!pauses_) {
            const auto tick = static_cast<std::uint32_t>(clock_.advance_ns(elapsed));
#ifdef EMPIRES_TOUCH_PROOF
            const auto& publication = game_.advance(tick, actions_, [&](const auto& f) { inspect(f); });
#else
            const auto& publication = game_.advance(tick, actions_);
#endif
            actions_.clear();
            if (name_entry_ != publication.name_entry) {
                input_.cancel_pointers();
                edges();
                name_entry_ = publication.name_entry;
            }
            if (!mute_ && !output_.push(game_.audio.render(publication.wait.tick)) && output_.available())
                throw std::runtime_error(SDL_GetError());
            persist_saves(game_, saves_);
            done_ = publication.status == EMPIRES_FINISHED;
        }
        if (!draw) return;
        const auto scale = config_.integer_scale ? def::FrameScale::integer : def::FrameScale::fit;
        if (!presenter_.draw(game_.picture(), def::Filter::Nearest, scale)) return;
        int w{}, h{};
        if (SDL_GetCurrentRenderOutputSize(display_.renderer(), &w, &h)) touch_layout({0, 0, w, h}, scale);
        if (w && h) overlay();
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
        // The game also asks for letters outside name entry, such as Y/N and puzzle rotation.
        const auto text_input = SDL_CreateProperties();
        SDL_SetBooleanProperty(text_input, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
        SDL_SetBooleanProperty(text_input, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
        SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
        SDL_StartTextInputWithProperties(display_.window(), text_input);
        SDL_DestroyProperties(text_input);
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
        if (argc != 3) throw std::invalid_argument("Expected ASSETS CAPTURE_DIR");
        def::sdl::Runtime sdl{SDL_INIT_VIDEO | SDL_INIT_AUDIO, "Ancient Empires touch proof"};
        const fs::path out(argv[2]);
        fs::create_directories(out);
        Saves saves(out / "saves", {});
        const Saves::Payload empty{};
        Session game({argv[1], 0, empty.data(), empty.data(), EMPIRES_SPEAKER, false});
        Settings config;
        config.touch = true;
        Host host(config, out / "empires.json", game, saves, opt);
        host.prove_touch(out);
#else
        const auto opt = arguments(argc, argv);
        if (opt.help) {
            std::cout << "empires_definitive [--assets DIR] [--saves DIR] [--config OLD_JSON]\n"
                         "  [--touch] [--fullscreen|--windowed] [--speaker|--tandy] [--mute]\n"
                         "  F10 or gamepad Start opens settings. Pause pauses the game.\n";
            return 0;
        }
        def::sdl::separate_pointer_devices();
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
            saves.get(GAME_SAVE_ACTIVE), saves.get(GAME_SAVE_TRANSFER), opt.sound, !opt.mute};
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
