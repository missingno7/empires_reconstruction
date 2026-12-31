/* src/ANIMFRAM.C: advance the round-end animation one frame, or finish it. */
#include "game.h"

/* ---- F_9DCC (original code at 0x9DCC) ---- */
/* F_9DCC -- advance the animation one frame, or finish it.  si/di are the
   two register variables holding the blit origin; the char field stores are
   written as the assignment inside the call argument. */
dos_int anim_frame_advance(struct round_trial *trial, dos_int n, dos_int pieces)
{
    struct slot_state *slots = &game_active_session()->slots;
    trial->attempts++;
    if (n + 9 != trial->winning_panel) {
        roundend_wait();
        if (trial->attempts == 1) {
            resource_load_record(round_scripts[trial->script_index].message_record_offset + 0x1023);
            hud_prompt_message_run((dos_char *)(game_active_session()->archive.record + 2), pieces);
            return 0;
        } else {
            dialog_energy_lost_show();
            energy_set(slots->active[slots->selected].state = 4);
            return -1;
        }
    }
    if (trial->attempts == 1) {
        energy_adjust(slots->active[slots->selected].state = 4);
    }
    const struct score_position dest = score_position_get(trial->marker_panel);
    const struct score_position source = score_position_get(trial->winning_panel);
    trial->marker_revealed = true;
    gfx_wipe_rect(source.x, source.y, 0x28, 0x1d, dest.x, dest.y - 0xb8);
    gfx_box(dest.x, dest.y - 0xb8, 0x28, 0x1d);
    return trial->attempts;
}
