/* slotcopy.c -- portable port of src/SLOTCOPY.C: save-slot transfer
 * copies.
 * One translation unit; the sections below were the separate member
 * sources of grouped module RELOC_F_AD25_F_ADCF and keep their original
 * ids.
 */
#include "game.h"

/* ---- F_AD25 (original code at 0xAD25) ---- */
void slot_archive_and_delete(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int i;

    for (i = 0; i < 10; i++) {
        if (!slots->transfer[i].text[0]) {
            slots->transfer[i] = slots->active[slots->selected];
            break;
        }
    }
    if (i == 10) {
        for (i = 1; i < 10; i++)
            slots->transfer[i - 1] = slots->transfer[i];
        slots->transfer[9] = slots->active[slots->selected];
    }
    slot_delete(slots->selected);
    slot_table_save();
}

/* ---- F_ADCF (original code at 0xADCF) ---- */
dos_int slot_reset_for_new_game(void)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_int i;

    for (i = 0; i < 10; i++) {
        if (!slots->transfer[i].text[0]) {
            slots->transfer[i] = slots->active[slots->selected];
            break;
        }
    }
    if (i == 10) {
        for (i = 1; i < 10; i++)
            slots->transfer[i - 1] = slots->transfer[i];
        slots->transfer[9] = slots->active[slots->selected];
    }
    slots->active[slots->selected].flags = 32;
    slots->active[slots->selected].state = 4;
    slots->active[slots->selected].value = 1;
    slots->active[slots->selected].option = 0;
    slots->active[slots->selected].resume_round = 0;
    slots->active[slots->selected].round_progress[0] = 0;
    slots->active[slots->selected].round_progress[1] = 0;
    slots->active[slots->selected].round_progress[2] = 0;
    slots->active[slots->selected].round_progress[3] = 0;
    slots->active[slots->selected].byte26 = 0;
    slot_table_save();
    return 0;   /* PORT: value unused (K&R implicit int) */
}
