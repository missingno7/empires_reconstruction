#ifndef EMPIRES_OPL_STATE_H
#define EMPIRES_OPL_STATE_H

#include "game_structs.h"

struct opl_state {
    bool program_loaded;
    uint8_t program[1924];
    dos_char amplitude_depth, note_select, vibrato_depth;
    dos_char channel_enabled[9];
    dos_char bank_enabled[11], bank_flags[11], channel_offset[9];
    dos_int enabled;
    dos_int tempo, scaled_tempo;
    dos_long last_pitch;
    dos_int pitch_octave;
    dos_char *pitch_table;
    dos_uchar note_octave[96], note_in_octave[96];
    dos_uint tuning[25][12];
    dos_char *channel_tuning[11];
    dos_uint channel_octave[11];
    struct gc91b_entry voice_parameters[18];
    dos_char voice_levels[18];
};

uint8_t *opl_program(void);

#endif
