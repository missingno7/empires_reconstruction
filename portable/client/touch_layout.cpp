#include "host.hpp"

namespace empires {

def::Box Host::remove_box() const
{
    const int width = 8 * 13 * label_scale_ + 16;
    const int picture_right = int(picture_bounds_.x + picture_bounds_.w);
    if (safe_.w - picture_right >= width + 8)
        return {safe_.w - width - 4, safe_.h / 2, width, minimum_target_};
    return {picture_right - width - int(picture_bounds_.w * .12),
            int(picture_bounds_.y + picture_bounds_.h * .20) - minimum_target_ / 2,
            width, minimum_target_};
}

def::Box Host::rotate_box() const
{
    const int right = int(picture_bounds_.x + picture_bounds_.w);
    const int w = std::max(minimum_target_, 48 * label_scale_ + 16);
    if (safe_.w - right >= w + 8)
        return {right + (safe_.w - right - w) / 2, safe_.h / 2, w, minimum_target_};
    return {right - w - 4, int(picture_bounds_.y + picture_bounds_.h) - minimum_target_ - 4,
            w, minimum_target_};
}


def::Box Host::keyboard_row(std::size_t row, int columns) const
{
    const auto row_h = keyboard_area_.h / int(key_rows.size());
    const auto row_w = row == key_rows.size() - 1 ? keyboard_area_.w : keyboard_area_.w * columns / 10;
    return {keyboard_area_.x + (keyboard_area_.w - row_w) / 2,
            keyboard_area_.y + int(row) * row_h, row_w, row_h};
}


def::Box Host::settings_box() const
{
    const int w = 64 * label_scale_ + 16;
    return {safe_.w - w - 4, 4, w, minimum_target_};
}


void Host::touch_layout(def::Box screen, def::FrameScale scale)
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


void Host::button(def::Box box, std::string_view label, bool round)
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


void Host::overlay()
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

}
