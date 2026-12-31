/* music.c -- ported from src/MUSIC.C (music arithmetic module: note-to-
 * divisor, octave table, tuning-table reset, cached voice-frequency
 * lookup).  Pure arithmetic, no hardware fragments.
 *
 * gc6c3 is generated as `dos_uchar gc6c3[25][24]` (portable/generated/
 * game_state.h), matching the historical `unsigned char gc6c3[][24]`
 * (src/MUSIC.C:22): gc6c3[n] indexes naturally, same as the original.
 */
#include "game.h"

dos_long music_note_to_divisor(dos_int a, dos_int b)
{
    dos_long t;
    dos_long u;
    dos_long l;

    l = (dos_long)(b * 100);
    t = ((dos_long)(a * 6) + l) * 52088L;
    t = t / (l * 25);
    u = t << 14;
    u = u * 9;
    u = u / 111875L;
    return (u);
}

void music_build_octave_table(dos_uint *p, dos_int a, dos_int b)
{
    dos_long l;
    dos_int i;

    *p = ((dos_uint)(l = music_note_to_divisor(a, b)) + 4) >> 3;
    p++;
    for (i = 1; i < 12; i++) {
        l = l * 106;
        *p = ((dos_uint)(l = l / 100) + 4) >> 3;
        p++;
    }
}

void music_reset_tuning_tables(void)
{
    struct opl_state *opl = &game_active_session()->opl;
    dos_uint r;
    dos_uint c;
    dos_uint a;
    dos_uint w;
    dos_uint p;
    dos_uint i;

    w = 4;
    for (a = i = 0; i < 25; i++, a += w)
        /* PORT: gc6c3[i] is dos_uchar[24] (unsigned); cast to dos_uint *
           for the word-stride table build, same as the historical
           unsigned-char-array-passed-as-unsigned-far-pointer call. */
        music_build_octave_table((dos_uint *)opl->tuning[i], a, 100);
    for (r = 0; r < 11; r++) {
        opl->channel_tuning[r] = (dos_char *)opl->tuning[0];
        opl->channel_octave[r] = 0;
    }
    for (p = 0, r = 0; r < 8; r++)
        for (c = 0; c < 12; c++, p++) {
            opl->note_octave[p] = r;
            opl->note_in_octave[p] = c;
        }
}

/* F_DF98 -- complete far-call and state update routine. */
void music_voice_frequency_lookup(dos_int i, dos_int val)
{
    struct opl_state *opl = &game_active_session()->opl;
    dos_int t;
    dos_long l;
    dos_int r;
    dos_int d;

    l = (dos_long)(val - 8192) * opl->scaled_tempo;
    if (opl->last_pitch == l) {
        opl->channel_tuning[i] = opl->pitch_table;
        opl->channel_octave[i] = opl->pitch_octave;
        return;
    }
    d = (dos_int)(l / 8192L);
    if (d < 0) {
        t = 24 - d;
        opl->pitch_octave = opl->channel_octave[i] = -(t / 25);
        r = (t - 24) % 25;
        if (r)
            r = 25 - r;
        goto finish;
    }
    opl->pitch_octave = opl->channel_octave[i] = d / 25;
    r = d % 25;
finish:
    opl->pitch_table = opl->channel_tuning[i] = (dos_char *)opl->tuning[r];
    opl->last_pitch = l;
}
