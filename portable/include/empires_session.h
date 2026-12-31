#ifndef EMPIRES_SESSION_H
#define EMPIRES_SESSION_H

#include "game_saves.h"
#include "game_text.h"
#include "game_wait.h"

struct empires_session;
struct empires_pixel_source {
    uint32_t asset;
    uint16_t x, y;
};

enum empires_action_kind {
    EMPIRES_UP, EMPIRES_DOWN, EMPIRES_LEFT, EMPIRES_RIGHT,
    EMPIRES_ACCEPT, EMPIRES_CANCEL, EMPIRES_USE, EMPIRES_BACKSPACE,
    EMPIRES_TEXT, EMPIRES_MENU, EMPIRES_TARGET,
};

struct empires_action {
    enum empires_action_kind kind;
    bool pressed;
    uint8_t value; /* Text byte, menu key 1..10, or target index in the current frame. */
};

enum empires_screen {
    EMPIRES_TITLE, EMPIRES_SIGN_IN, EMPIRES_NAME_ENTRY, EMPIRES_MAP,
    EMPIRES_CHAMBER, EMPIRES_PUZZLE, EMPIRES_DIALOG, EMPIRES_OPEN_MENU,
};

enum empires_target_kind {
    EMPIRES_CONTINUE, EMPIRES_MENU_TAB, EMPIRES_MENU_ROW, EMPIRES_CAVERN,
    EMPIRES_SLOT, EMPIRES_NEW_SLOT, EMPIRES_REMOVE_SLOT, EMPIRES_DIALOG_BUTTON,
    EMPIRES_PIECE, EMPIRES_ROTATE_PIECE, EMPIRES_HUD_TOOL, EMPIRES_VOLUME_CONTROL,
};

struct empires_target {
    enum empires_target_kind kind;
    int16_t x, y, width, height; /* Logical picture pixels. Zero extent means an action beside the picture. */
    uint8_t item;
};

enum empires_audio_backend { EMPIRES_SPEAKER, EMPIRES_TANDY, EMPIRES_OPL };

enum empires_setting_name {
    EMPIRES_MUSIC_VOLUME, EMPIRES_SOUND_VOLUME, EMPIRES_INTERPOLATION,
    EMPIRES_FULLSCREEN, EMPIRES_INTEGER_SCALING, EMPIRES_TOUCH_CONTROLS,
    EMPIRES_SETTING_COUNT,
};

struct empires_setting {
    enum empires_setting_name name;
    int value, minimum, maximum, step; /* For Yes/No, use 0, 1, 1. */
};

struct empires_host_options {
    const struct empires_setting *settings;
    size_t count;
    bool debug;
};

enum empires_setting_phase { EMPIRES_PREVIEW, EMPIRES_KEEP, EMPIRES_REVERT };

struct empires_setting_change {
    enum empires_setting_name name;
    enum empires_setting_phase phase;
    int value;
};

struct empires_session_config {
    const char *asset_directory;
    uint16_t seed;
    const uint8_t *active_save;   /* GAME_SAVE_BYTES bytes, or NULL. */
    const uint8_t *transfer_save; /* GAME_SAVE_BYTES bytes, or NULL. */
    enum empires_audio_backend audio_backend;
    bool publish_audio;
    bool publish_scene;
};

enum empires_object_kind {
    EMPIRES_EXPLORER, EMPIRES_INTRO_SPRITE, EMPIRES_ACTOR, EMPIRES_PLATFORM,
    EMPIRES_PROJECTILE, EMPIRES_BEAM, EMPIRES_ARTIFACT, EMPIRES_SWITCH,
    EMPIRES_PUZZLE_PIECE, EMPIRES_HUD_PART,
};

struct empires_object {
    enum empires_object_kind kind;
    uint32_t slot, generation, asset;
    int16_t x, y, width, height;
    uint16_t animation, phase;
    bool mirrored;
    /* A drawable captures VGA coverage in native draw order. A semantic
     * object can have no pixels, for example a switch baked into the board. */
    int16_t left, top, right, bottom;
    uint32_t pixels;
    bool drawable;
};

struct empires_scene {
    uint32_t epoch, tick, deadline, picture_generation, revision;
    const struct empires_object *objects;
    size_t count;
    const uint8_t *ink, *under, *coverage;
    bool drawable;
};

enum empires_event_kind { EMPIRES_TEXT_RUN, EMPIRES_CUE_REQUEST, EMPIRES_AUDIO_WRITE, EMPIRES_SETTING_CHANGE };

enum empires_audio_kind {
    EMPIRES_OPL_WRITE, EMPIRES_PIT_DIVISOR, EMPIRES_SPEAKER_GATE, EMPIRES_NIBBLE_WRITE,
};

struct empires_audio_write {
    enum empires_audio_kind kind;
    uint16_t a, b;
    bool effects;
};

struct empires_event {
    enum empires_event_kind kind;
    uint32_t tick;
    union {
        struct game_text_run text;
        int16_t cue;
        struct empires_audio_write audio;
        struct empires_setting_change setting;
    } value;
    uint32_t source_slot; /* Zero for a cue without a world source. */
};

enum empires_session_status { EMPIRES_WAITING, EMPIRES_FINISHED, EMPIRES_ERROR };

struct empires_frame {
    enum empires_session_status status;
    struct game_wait_request wait;
    const uint8_t *indices; /* 320 by 200, row-major. */
    const uint8_t *rgb6;    /* 256 consecutive RGB triplets. */
    uint32_t picture_generation;
    const struct empires_event *events;
    size_t event_count;
    const char *error;
    bool name_entry;
    enum empires_screen screen;
    const struct empires_target *targets;
    size_t target_count;
    const struct empires_scene *scene;
    const struct empires_pixel_source *art; /* Optional 320 by 200 raster bindings. */
    int16_t active_cue, active_music; /* -1 when the driver has no stream. */
    uint32_t cue_instance, music_instance;
};

#ifdef __cplusplus
extern "C" {
#endif
struct empires_session *empires_session_create(const struct empires_session_config *config);
/* Copies options on creation. Omit settings for the original three-row F3 menu. */
struct empires_session *empires_session_create_with_options(const struct empires_session_config *config,
                                                           const struct empires_host_options *options);

/* Advance through the next handoff using the given absolute tick budget.
 * The actions arrive at that tick, in order, even if an earlier handoff
 * leaves them pending. A host serializes advances across its sessions. A frame's
 * views expire on the next advance or on destroy. Returns false for an
 * invalid call or an allocation failure while queueing the actions. */
bool empires_session_advance(struct empires_session *session, uint32_t time,
                            const struct empires_action *actions, size_t count,
                            struct empires_frame *frame);
bool empires_session_save(const struct empires_session *session, unsigned record,
                         void *bytes, size_t size);
void empires_session_destroy(struct empires_session *session);
/* Opt in before advancing. Classic output is independent of these bindings. */
bool empires_session_enable_art(struct empires_session *session);

enum empires_art_kind { EMPIRES_ART_BITMAP, EMPIRES_ART_GLYPH };
struct empires_art_item {
    enum empires_art_kind kind;
    uint32_t asset;
    uint16_t record, part, width, height;
    const uint8_t *indices, *mask, *palette;
};
typedef void (*empires_art_sink)(void *context, const struct empires_art_item *item);
/* Enumerate the decoded art of a verified original installation. */
bool empires_classic_art(const char *directory, empires_art_sink sink, void *context);
typedef void (*empires_audio_sink)(void *context, const struct empires_event *event);
/* Render one pass through the original sequencer. Returns elapsed PIT ticks. */
uint32_t empires_classic_sound(const char *directory, enum empires_audio_backend backend,
                               bool music, unsigned item, empires_audio_sink sink, void *context);
#ifdef __cplusplus
}
#endif

#endif
