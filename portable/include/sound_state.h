#ifndef EMPIRES_SOUND_STATE_H
#define EMPIRES_SOUND_STATE_H

#include "sound.h"

enum { SOUND_EVENT_LOG_CAPACITY = 4096 };

struct sound_state {
    uint8_t *cue_resource;
    uint8_t *voice_resource;
    dos_char *track_buffer;
    dos_int track_record;
    dos_int effects_enabled, music_enabled;
    dos_int suspended_requests;
    dos_int backend, voice_count;
    dos_uint backend_port;
    dos_int stream_active, stream_flags, repeat_flag;
    dos_int cue_index, cue_position, cue_control;
    dos_int cue_length, cue_delay, cue_note_delay;
    dos_int cue_scale, cue_scale_adjust;
    uint8_t cue_delay_fraction[2];
    dos_uint cue_base, cue_segment, voice_base, voice_segment;
    dos_int voice_mode, voice_index;
    dos_int voice_scale, voice_scale_adjust;
    dos_int voice_blocked[4];
    dos_int voice_positions[4], voice_starts[4];
    dos_int voice_delays[4], voice_modes[4], voice_active[4];
    dos_int voice_hold[4], voice_lengths[4], voice_rests[4], voice_retune_value[4];
    uint8_t pause_stream_words[40];
    uint8_t voice_delay_fractions[8];
    struct sound_event events[SOUND_EVENT_LOG_CAPACITY];
    size_t events_written;
    uint32_t service_ticks;
    int origin;
    uint32_t cue_instance, music_instance;
    sound_cue_sink cue_sink;
    void *cue_context;
    void (*write_sink)(void *context, int kind, uint16_t a, uint16_t b, bool effects);
};

#endif
