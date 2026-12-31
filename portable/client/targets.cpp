#include "host.hpp"

namespace empires {

std::optional<std::size_t> Host::remove_action() const
{
    const auto button = std::ranges::find(targets_, EMPIRES_REMOVE_SLOT, &empires_target::kind);
    return button == targets_.end() ? std::optional<std::size_t>{} : std::size_t(button - targets_.begin());
}


void Host::key_cell(std::size_t row, int index)
{
    if (row < key_rows.size() - 1) tap(EMPIRES_TEXT, static_cast<std::uint8_t>(key_rows[row][index]));
    else {
        constexpr std::array actions{EMPIRES_USE, EMPIRES_BACKSPACE, EMPIRES_ACCEPT, EMPIRES_CANCEL};
        tap(actions[index]);
    }
}


std::optional<std::size_t> Host::hit_target(int x, int y) const
{
    if (screen_ == EMPIRES_DIALOG && targets_.size() == 1) return 0;
    const auto point = picture_bounds_.point(320, 200, float(x), float(y));
    if (!point || point->x < 0 || point->y < 0 || point->x >= 320 || point->y >= 200) return {};
    return hit_target(*point);
}


std::optional<std::size_t> Host::hit_target(def::FramePoint point) const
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


void Host::choose(std::size_t target)
{
    if (std::ranges::none_of(actions_, [](auto action) { return action.kind == EMPIRES_TARGET; }))
        actions_.push_back({EMPIRES_TARGET, true, static_cast<std::uint8_t>(target)});
}


void Host::pointer(const def::sdl::Pointer& p)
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

}
