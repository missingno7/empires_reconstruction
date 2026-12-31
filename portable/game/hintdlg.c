/* src/HINTDLG.C: tutorial hint dialog trigger. */
#include "game.h"

/* ---- F_D4B3 (original code at 0xD4B3) ---- */
/* F_D4B3 -- toggle one bit in the current record's mask and, if it was set,
   look up its string and hand it on.  27-byte records at slot_table. */
void tutorial_hint_dialog_show(dos_int n)
{
    struct slot_state *slots = &game_active_session()->slots;
    dos_uchar *p;

    if (slots->active[slots->selected].option == 0)
        return;
    if (slots->active[slots->selected].pending & (1 << n)) {
        slots->active[slots->selected].pending ^= (1 << n);
        resource_load_record_alloc(0x101d, &p);
        struct dialog hint = g2356;
        hint.text = (dos_char *)(p + dos_rd16(p + 2 * n) + 2);
        dialog_run(&hint);
        game_free(p);
    }
}
