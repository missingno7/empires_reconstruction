#include "game.h"

static dos_int complete(void)
{
    game_active_session()->debug.complete_chamber = true;
    return 0;
}

static dos_int collect(void)
{
    game_active_session()->debug.collect_pieces = true;
    return 0;
}

static dos_int unlimited(void)
{
    struct game_session *game = game_active_session();
    struct dialog prompt = {.kind = 7, .title = (dos_char *)"Unlimited Energy", .sub = 1,
        .text = (dos_char *)"Do you want unlimited energy?", .initial = (dos_uchar)game->debug.unlimited_energy,
        .cx = -1, .cy = -1, .w = -1, .lines = -1};
    const dos_int choice = dialog_run(&prompt);
    if (choice >= 0) game->debug.unlimited_energy = choice != 0;
    return 1;
}

struct menu_record game_debug_menu(void)
{
    static dos_char label[] = "Debug F4";
    static dos_char rows[] = "Complete Chamber\nCollect All Pieces\nUnlimited Energy";
    static void (*callbacks[])(void) = {
        (void (*)(void))complete, (void (*)(void))collect, (void (*)(void))unlimited,
    };
    return (struct menu_record){.label = label, .label_width = 78, .count = 3,
        .text = rows, .callbacks = callbacks, .width = 160, .x = 220};
}
