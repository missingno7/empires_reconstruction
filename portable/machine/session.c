#include "empires_session.h"
#include "art_raster.h"
#include "game.h"

#include <stdio.h>

struct scheduled_action {
    uint32_t tick;
    struct empires_action action;
};

struct empires_session {
    struct game_session game;
    sync_mutex mutex;
    sync_cond changed;
    sync_thread worker;
    bool parked, done, ending, reported;
    uint32_t budget;
    struct game_wait_request wait;
    struct scheduled_action *actions;
    size_t next_action, action_count;
    struct empires_event *events;
    size_t event_count;
    char error[160];
};

static void release_run(struct empires_session *session)
{
    struct keyboard_state *keyboard = &session->game.keyboard;
    if (keyboard->fifo_ready) {
        sync_cond_destroy(&keyboard->fifo_cond);
        sync_mutex_destroy(&keyboard->fifo_mutex);
        keyboard->fifo_ready = false;
    }
    resource_staging_shutdown();
    resource_archives_close();
    gfx_framebuffer_shutdown();
    game_release_allocations();
    game_bind_session(NULL);
    sync_mutex_lock(&session->mutex);
    session->done = true;
    sync_cond_signal(&session->changed);
    sync_mutex_unlock(&session->mutex);
}

static _Noreturn void end_at_wait(struct empires_session *session)
{
    release_run(session);
    sync_thread_end();
}

static void report_resource_failure(int directory, const char *message)
{
    struct empires_session *session = game_active_session()->clock.wait_context;
    snprintf(session->error, sizeof session->error, "DAT %d: %s", directory, message);
    end_at_wait(session);
}

static void clear_events(struct empires_session *session)
{
    for (size_t i = 0; i < session->event_count; ++i)
        if (session->events[i].kind == EMPIRES_TEXT_RUN)
            free((void *)session->events[i].value.text.glyphs);
    session->event_count = 0;
}

static void append_event(struct empires_session *session, struct empires_event event)
{
    if (session->event_count % 32 == 0) {
        struct empires_event *events = realloc(session->events,
            (session->event_count + 32) * sizeof event);
        if (!events) {
            if (event.kind == EMPIRES_TEXT_RUN)
                free((void *)event.value.text.glyphs);
            snprintf(session->error, sizeof session->error, "could not publish game event");
            end_at_wait(session);
        }
        session->events = events;
    }
    session->events[session->event_count++] = event;
}

static void publish_text(void *context, const struct game_text_run *run)
{
    struct empires_session *session = context;
    uint8_t *glyphs = malloc(run->length ? run->length : 1);
    if (!glyphs) {
        snprintf(session->error, sizeof session->error, "could not copy game text");
        end_at_wait(session);
    }
    memcpy(glyphs, run->glyphs, run->length);
    struct empires_event event = {.kind = EMPIRES_TEXT_RUN, .tick = session->game.clock.ticks,
                                  .value.text = *run};
    event.value.text.glyphs = glyphs;
    append_event(session, event);
}

static void publish_cue(void *context, int16_t cue)
{
    struct empires_session *session = context;
    append_event(session, (struct empires_event){.kind = EMPIRES_CUE_REQUEST,
        .tick = session->game.clock.ticks, .value.cue = cue, .source_slot = session->game.scene_source});
}

static void publish_setting(void *context, struct empires_setting_change change)
{
    struct empires_session *session = context;
    append_event(session, (struct empires_event){.kind = EMPIRES_SETTING_CHANGE,
        .tick = session->game.clock.ticks, .value.setting = change});
}

static void publish_audio(void *context, int kind, uint16_t a, uint16_t b, bool effects)
{
    struct empires_session *session = context;
    append_event(session, (struct empires_event){.kind = EMPIRES_AUDIO_WRITE,
        .tick = session->game.clock.ticks,
        .value.audio = {(enum empires_audio_kind)kind, a, b, effects}});
}

static void deliver_action(struct empires_action action)
{
    static const uint8_t scans[] = {0x48, 0x50, 0x4b, 0x4d, 0x1c, 1, 0x39, 0x0e};
    static const uint8_t ascii[] = {0, 0, 0, 0, 13, 27, 32, 8};
    if (action.kind == EMPIRES_TEXT)
        input_key_event(0, action.pressed, action.value);
    else if (action.kind == EMPIRES_MENU)
        input_key_event((uint8_t)(0x3a + action.value), action.pressed, 0);
    else if (action.kind == EMPIRES_TARGET) {
        if (action.pressed) game_ui_press(action.value);
    }
    else
        input_key_event(scans[action.kind], action.pressed, ascii[action.kind]);
}

static void yield_worker(struct empires_session *session, struct game_wait_request request)
{
    sync_mutex_lock(&session->mutex);
    request.tick = session->game.clock.ticks;
    session->wait = request;
    session->parked = true;
    sync_cond_signal(&session->changed);
    while (session->parked && !session->ending)
        sync_cond_wait(&session->changed, &session->mutex);
    bool ending = session->ending;
    sync_mutex_unlock(&session->mutex);
    if (ending)
        end_at_wait(session);
}

static bool wait_ready(const struct empires_session *session, struct game_wait_request request,
                       bool delivered_action)
{
    switch (request.reason) {
    case GAME_WAIT_DEADLINE: return session->game.clock.ticks >= request.target;
    case GAME_WAIT_POLL: return delivered_action || session->game.clock.ticks >= request.target;
    case GAME_WAIT_ACTION_OR_DEADLINE:
        return session->game.keyboard.fifo_count != 0 || session->game.clock.ticks >= request.target;
    case GAME_WAIT_ACTION: return session->game.keyboard.fifo_count != 0;
    case GAME_WAIT_CUE: return !sound_cue_pending();
    case GAME_WAIT_CONTENT:
    case GAME_CONTENT_READY: return session->game.clock.ticks >= session->budget;
    }
    return false;
}

static void service_wait(void *context, const struct game_wait_request *request)
{
    struct empires_session *session = context;
    yield_worker(session, *request);
    for (;;) {
        bool delivered = false;
        while (session->next_action < session->action_count) {
            const struct scheduled_action *next = &session->actions[session->next_action];
            if (next->tick > session->game.clock.ticks)
                break;
            deliver_action(next->action);
            ++session->next_action;
            delivered = true;
        }
        if (wait_ready(session, *request, delivered))
            return;
        if (session->game.clock.ticks >= session->budget)
            yield_worker(session, *request);
        else
            timer_service_tick();
    }
}

static void run_worker(void *arg)
{
    struct empires_session *session = arg;
    game_bind_session(&session->game);
    timer_service_set_manual(true);
    game_host_set_wait_handler(service_wait, session);
    resource_set_failure_handler(report_resource_failure);
    game_text_set_sink(publish_text, session);
    sound_set_cue_sink(publish_cue, session);
    game_main();
    release_run(session);
}

struct empires_session *empires_session_create(const struct empires_session_config *config)
{
    return empires_session_create_with_options(config, NULL);
}

struct empires_session *empires_session_create_with_options(const struct empires_session_config *config,
                                                           const struct empires_host_options *options)
{
    if (!config || !config->asset_directory || (unsigned)config->audio_backend > EMPIRES_OPL)
        return NULL;
    if (options && (options->count > EMPIRES_SETTING_COUNT || (options->count && !options->settings)))
        return NULL;
    struct empires_session *session = calloc(1, sizeof *session);
    if (!session)
        return NULL;
    game_session_init(&session->game);
    if (options) {
        for (size_t i = 0; i < options->count; ++i) {
            struct empires_setting setting = options->settings[i];
            if ((unsigned)setting.name >= EMPIRES_SETTING_COUNT || setting.minimum < 0 ||
                setting.maximum > 200 || setting.minimum >= setting.maximum ||
                setting.step < 1 || setting.step > 200 || setting.value < setting.minimum ||
                setting.value > setting.maximum || session->game.settings[setting.name].step ||
                (setting.name >= EMPIRES_INTERPOLATION &&
                 (setting.minimum != 0 || setting.maximum != 1 || setting.step != 1))) {
                free(session);
                return NULL;
            }
            session->game.settings[setting.name] = setting;
        }
        session->game.debug.enabled = options->debug;
        session->game.setting_sink = publish_setting;
        session->game.setting_context = session;
    }
    if (config->publish_scene && !(session->game.scene = game_scene_create())) {
        free(session);
        return NULL;
    }
    session->game.hosted = true;
    session->game.host_seed = config->seed;
    session->game.sound.backend = (dos_int)config->audio_backend;
    if (config->publish_audio)
        session->game.sound.write_sink = publish_audio;
    game_saves_use_memory(&session->game);
    if (config->active_save)
        game_saves_import(&session->game, GAME_SAVE_ACTIVE, config->active_save, GAME_SAVE_BYTES);
    if (config->transfer_save)
        game_saves_import(&session->game, GAME_SAVE_TRANSFER, config->transfer_save, GAME_SAVE_BYTES);
    struct game_session *previous = game_bind_session(&session->game);
    resource_set_asset_dir(config->asset_directory);
    game_bind_session(previous);

    sync_mutex_init(&session->mutex);
    sync_cond_init(&session->changed);
    if (!sync_thread_start(&session->worker, run_worker, session)) {
        empires_session_destroy(session);
        return NULL;
    }
    sync_mutex_lock(&session->mutex);
    while (!session->parked && !session->done)
        sync_cond_wait(&session->changed, &session->mutex);
    sync_mutex_unlock(&session->mutex);
    return session;
}

static bool queue_actions(struct empires_session *session, uint32_t tick,
                          const struct empires_action *actions, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if ((unsigned)actions[i].kind > EMPIRES_TARGET ||
            (actions[i].kind == EMPIRES_MENU && (actions[i].value < 1 || actions[i].value > 10)))
            return false;
    if (!count)
        return true;
    const size_t remaining = session->action_count - session->next_action;
    if (count > SIZE_MAX / sizeof *session->actions - session->action_count)
        return false;
    struct scheduled_action *queued = realloc(session->actions,
        (session->action_count + count) * sizeof *queued);
    if (!queued)
        return false;
    memmove(queued, queued + session->next_action, remaining * sizeof *queued);
    for (size_t i = 0; i < count; ++i)
        queued[remaining + i] = (struct scheduled_action){tick, actions[i]};
    session->actions = queued;
    session->next_action = 0;
    session->action_count = remaining + count;
    return true;
}

bool empires_session_advance(struct empires_session *session, uint32_t time,
                            const struct empires_action *actions, size_t count,
                            struct empires_frame *frame)
{
    if (!session || !frame || (count && !actions))
        return false;
    sync_mutex_lock(&session->mutex);
    if (time < session->budget || (!session->done && !queue_actions(session, time, actions, count))) {
        sync_mutex_unlock(&session->mutex);
        return false;
    }
    session->budget = time;
    if (!session->reported) {
        session->reported = true;
    } else if (!session->done) {
        clear_events(session);
        session->parked = false;
        sync_cond_signal(&session->changed);
        while (!session->parked && !session->done)
            sync_cond_wait(&session->changed, &session->mutex);
    } else {
        clear_events(session);
    }
    *frame = (struct empires_frame){
        .status = session->error[0] ? EMPIRES_ERROR : session->done ? EMPIRES_FINISHED : EMPIRES_WAITING,
        .wait = session->wait,
        .indices = session->game.surface.visible,
        .rgb6 = session->game.surface.palette,
        .picture_generation = session->game.surface.generation,
        .events = session->events,
        .event_count = session->event_count,
        .error = session->error[0] ? session->error : NULL,
        .name_entry = session->game.slots.editing_name,
        .screen = session->game.ui.screen,
        .targets = session->game.ui.targets,
        .target_count = session->done ? 0 : session->game.ui.count,
        .scene = session->done ? NULL : game_scene_view(&session->game),
        .art = session->game.art ? session->game.art->visible : NULL,
        .active_cue = session->game.sound.stream_active ? session->game.sound.cue_index : -1,
        .active_music = session->game.sound.voice_mode ? session->game.sound.track_record : -1,
        .cue_instance = session->game.sound.cue_instance,
        .music_instance = session->game.sound.music_instance,
    };
    frame->wait.tick = session->game.clock.ticks;
    sync_mutex_unlock(&session->mutex);
    return true;
}

bool empires_session_enable_art(struct empires_session *session)
{
    if (!session || session->reported) return false;
    if (!session->game.art) session->game.art = calloc(1, sizeof(*session->game.art));
    return session->game.art != NULL;
}

bool empires_session_save(const struct empires_session *session, unsigned record,
                         void *bytes, size_t size)
{
    return session && game_saves_export(&session->game, record, bytes, size);
}

void empires_session_destroy(struct empires_session *session)
{
    if (!session)
        return;
    sync_mutex_lock(&session->mutex);
    session->ending = true;
    sync_cond_signal(&session->changed);
    sync_mutex_unlock(&session->mutex);
    sync_thread_join(&session->worker);
    sync_cond_destroy(&session->changed);
    sync_mutex_destroy(&session->mutex);
    clear_events(session);
    free(session->events);
    free(session->actions);
    game_scene_destroy(session->game.scene);
    free(session->game.art);
    free(session);
}
