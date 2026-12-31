/* The game's F3 controls publish host settings through the session. */
#include "game.h"

#include <stdio.h>

static void change_setting(struct empires_setting *setting, enum empires_setting_phase phase, int value)
{
    struct game_session *game = game_active_session();
    if (phase == EMPIRES_KEEP) setting->value = value;
    game->setting_sink(game->setting_context,
                       (struct empires_setting_change){setting->name, phase, value});
}

static void volume_targets(const char *percent_line)
{
    const struct dialog_state *box = &game_active_session()->dialog;
    const int x = box->body_x;
    const int y = box->body_y;
    const dos_int previous_sheet = sprite_sheet_index_get();
    sprite_sheet_select(0);
    const int line = dialog_line_height_get();
    const int arrows = x + text_line_width((dos_char *)"Use Left");
    const int split = x + text_line_width((dos_char *)percent_line) / 2;
    const int keys = x + text_line_width((dos_char *)"Enter to keep, ");
    sprite_sheet_select(previous_sheet);
    game_ui_begin(EMPIRES_DIALOG);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 0, x, y, arrows - x, line);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 1, arrows, y, box->x + box->width - 5 - arrows, line);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 2, x, y + line, keys - x, line);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 3, keys, y + line, box->x + box->width - 5 - keys, line);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 0, x, y + 2 * line, split - x, line);
    game_ui_target(EMPIRES_VOLUME_CONTROL, 1, split, y + 2 * line, box->x + box->width - 5 - split, line);
}

static dos_int volume_dialog(enum empires_setting_name id, const char *title, const char *label)
{
    struct game_session *game = game_active_session();
    struct game_ui prior = game->ui;
    struct empires_setting *setting = &game->settings[id];
    int value = setting->value;
    dos_char text[128];
    struct dialog prompt = {.kind = 1, .title = (dos_char *)title, .text = text,
                            .cx = -1, .cy = -1, .w = -1, .lines = -1};
    const dos_int outer = keyboard_chain_active();
    keyboard_chain_enable();
    ui_overlay_show();
    sound_start();
    const dos_int menu_state = menu_list_active();
    menu_list_disable();
    keyboard_buffer_drain();

    bool first = true;
    dos_int key;
    do {
        const char *instructions = "Use Left/Right to change\nEnter to keep, Esc to cancel\n";
        snprintf((char *)text, sizeof text, "%s%s: %d%%", instructions, label, value);
        dialog_draw(&prompt, first);
        volume_targets((const char *)text + strlen(instructions));
        do {
            key = keyboard_read_blocking_hotkeys();
            int target = game_ui_choice(key, EMPIRES_VOLUME_CONTROL);
            static const dos_int keys[] = {0x14b, 0x14d, 13, 27};
            if (target >= 0) key = keys[target];
        } while (key != 0x14b && key != 0x14d && key != 13 && key != 27);
        if (key == 0x14b || key == 0x14d) {
            value += key == 0x14b ? -setting->step : setting->step;
            if (value < setting->minimum) value = setting->minimum;
            if (value > setting->maximum) value = setting->maximum;
            change_setting(setting, EMPIRES_PREVIEW, value);
        }
        dialog_restore_screen();
        first = false;
    } while (key != 13 && key != 27);
    change_setting(setting, key == 13 ? EMPIRES_KEEP : EMPIRES_REVERT,
                   key == 13 ? value : setting->value);
    if (menu_state) menu_list_enable();
    sound_request_count_dec();
    ui_overlay_hide();
    if (!outer) keyboard_chain_disable();
    keyboard_buffer_drain();
    game->ui = prior;
    return 1;
}

static void preview_choice(void *context, dos_int value)
{
    change_setting(context, EMPIRES_PREVIEW, value);
}

static dos_int choice_dialog(enum empires_setting_name id, const char *title, const char *text)
{
    struct empires_setting *setting = &game_active_session()->settings[id];
    struct dialog prompt = {.kind = 7, .title = (dos_char *)title, .sub = 1,
        .text = (dos_char *)text, .initial = (dos_uchar)setting->value,
        .cx = -1, .cy = -1, .w = -1, .lines = -1};
    const dos_int choice = dialog_run_preview(&prompt, preview_choice, setting);
    change_setting(setting, choice >= 0 ? EMPIRES_KEEP : EMPIRES_REVERT,
                   choice >= 0 ? choice : setting->value);
    return 1;
}

static dos_int music_volume(void) { return volume_dialog(EMPIRES_MUSIC_VOLUME, "Music Volume", "Music volume"); }
static dos_int sound_volume(void) { return volume_dialog(EMPIRES_SOUND_VOLUME, "Sound Effects Volume", "Sound effects volume"); }
static dos_int interpolation(void) { return choice_dialog(EMPIRES_INTERPOLATION, "Interpolation", "Do you want interpolation on?"); }
static dos_int fullscreen(void) { return choice_dialog(EMPIRES_FULLSCREEN, "Fullscreen", "Do you want fullscreen on?"); }
static dos_int scaling(void) { return choice_dialog(EMPIRES_INTEGER_SCALING, "Integer Scaling", "Do you want integer scaling on?"); }
static dos_int touch(void) { return choice_dialog(EMPIRES_TOUCH_CONTROLS, "Touch Controls", "Do you want touch controls on?"); }

void game_options_menu(struct game_session *game, struct menu_record *record)
{
    static const struct {
        const char *label;
        dos_int (*activate)(void);
        int setting;
    } rows[] = {
        {"New User Messages", options_toggle_option, -1},
        {"Music", options_toggle_music, -1},
        {"Music Volume", music_volume, EMPIRES_MUSIC_VOLUME},
        {"Sound Effects", options_toggle_sound, -1},
        {"Sound Effects Volume", sound_volume, EMPIRES_SOUND_VOLUME},
        {"Interpolation", interpolation, EMPIRES_INTERPOLATION},
        {"Fullscreen", fullscreen, EMPIRES_FULLSCREEN},
        {"Integer Scaling", scaling, EMPIRES_INTEGER_SCALING},
        {"Touch Controls", touch, EMPIRES_TOUCH_CONTROLS},
    };
    struct menu_state *menu = &game->menu;
    size_t length = 0;
    record->count = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        if (rows[i].setting >= 0 && !game->settings[rows[i].setting].step) continue;
        if (length) menu->options_text[length++] = '\n';
        const size_t size = strlen(rows[i].label);
        memcpy(menu->options_text + length, rows[i].label, size);
        length += size;
        menu->options_callbacks[record->count++] = (void (*)(void))rows[i].activate;
    }
    menu->options_text[length] = '\0';
    record->text = (dos_char *)menu->options_text;
    record->callbacks = menu->options_callbacks;
    record->width = 170;
}
