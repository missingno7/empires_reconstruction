#include "empires_session.h"
#include "sha256.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct tape_entry {
    uint32_t tick;
    struct empires_action action;
};

/* A bounded diagnostic digest chain. The engine provides one-shot hashing.
 * Each full block hashes the preceding digest followed by the next 64 KiB. */
struct trace_hash {
    uint8_t block[32 + 65536];
    size_t used;
};

static void trace_update(struct trace_hash *trace, const void *data, size_t size)
{
    const uint8_t *bytes = data;
    while (size) {
        size_t n = sizeof trace->block - 32 - trace->used;
        if (n > size) n = size;
        memcpy(trace->block + 32 + trace->used, bytes, n);
        trace->used += n;
        bytes += n;
        size -= n;
        if (trace->used == sizeof trace->block - 32) {
            def_sha256(trace->block, sizeof trace->block, trace->block);
            trace->used = 0;
        }
    }
}

struct replay {
    struct empires_session *session;
    struct tape_entry *entries;
    size_t entry_count, next_entry;
    uint32_t last_tick;
    bool finished;
    bool stopped;
    uint32_t frames;
    unsigned waits_seen;
    uint32_t chamber;
    struct trace_hash trace;
};

static bool save_path(char *path, size_t size, const char *prefix, unsigned record)
{
    int length = snprintf(path, size, "%s.%u", prefix, record);
    return length >= 0 && (size_t)length < size;
}

static bool load_save(const char *prefix, unsigned record, uint8_t bytes[GAME_SAVE_BYTES],
                      bool *present)
{
    char path[2048];
    if (!save_path(path, sizeof path, prefix, record))
        return false;
    FILE *file = fopen(path, "rb");
    *present = file != NULL;
    if (!file)
        return errno == ENOENT;
    size_t read = fread(bytes, 1, GAME_SAVE_BYTES, file);
    int extra = fgetc(file);
    bool valid = read == GAME_SAVE_BYTES && extra == EOF && !ferror(file);
    fclose(file);
    return valid;
}

static bool tape_action(unsigned scan, unsigned ascii, struct empires_action *action)
{
    action->pressed = scan < 0x80;
    action->value = 0;
    scan &= 0x7f;
    switch (scan) {
    case 0x48: action->kind = EMPIRES_UP; break;
    case 0x50: action->kind = EMPIRES_DOWN; break;
    case 0x4b: action->kind = EMPIRES_LEFT; break;
    case 0x4d: action->kind = EMPIRES_RIGHT; break;
    case 0x1c: action->kind = EMPIRES_ACCEPT; break;
    case 0x01: action->kind = EMPIRES_CANCEL; break;
    case 0x39: action->kind = EMPIRES_USE; break;
    case 0x0e: action->kind = EMPIRES_BACKSPACE; break;
    default:
        if (scan >= 0x3b && scan <= 0x44) {
            action->kind = EMPIRES_MENU;
            action->value = (uint8_t)(scan - 0x3a);
        } else if (ascii != 0 || !action->pressed) {
            action->kind = EMPIRES_TEXT;
            action->value = (uint8_t)ascii;
        } else {
            return false;
        }
    }
    return true;
}

static bool open_replay(struct replay *replay, const char *assets, const char *tape)
{
    FILE *input = fopen(tape, "r");
    if (!input)
        return false;
    unsigned seed;
    bool valid = fscanf(input, "%u %" SCNu32, &seed, &replay->last_tick) == 2 && seed <= UINT16_MAX;
    uint32_t tick;
    unsigned scan, ascii;
    int fields = 0;
    while (valid && (fields = fscanf(input, "%" SCNu32 " %u %u", &tick, &scan, &ascii)) == 3) {
        /* Num Lock is a BIOS-only modifier in these recordings. */
        if (scan == 0x45 || scan == 0xc5)
            continue;
        struct empires_action action;
        if (scan > UINT8_MAX || ascii > UINT8_MAX || tick > replay->last_tick ||
            (replay->entry_count && tick < replay->entries[replay->entry_count - 1].tick) ||
            !tape_action(scan, ascii, &action)) {
            valid = false;
            break;
        }
        struct tape_entry *entries = realloc(replay->entries, (replay->entry_count + 1) * sizeof *entries);
        if (!entries) {
            valid = false;
            break;
        }
        replay->entries = entries;
        replay->entries[replay->entry_count++] = (struct tape_entry){tick, action};
    }
    valid = valid && fields == EOF && !ferror(input);
    fclose(input);
    if (!valid)
        return false;
    uint8_t slot_bytes[2][GAME_SAVE_BYTES];
    bool active, transfer;
    if (!load_save(tape, GAME_SAVE_ACTIVE, slot_bytes[0], &active) ||
        !load_save(tape, GAME_SAVE_TRANSFER, slot_bytes[1], &transfer))
        return false;
    struct empires_session_config config = {
        .asset_directory = assets,
        .seed = (uint16_t)seed,
        .active_save = active ? slot_bytes[0] : NULL,
        .transfer_save = transfer ? slot_bytes[1] : NULL,
    };
    replay->session = empires_session_create(&config);
    return replay->session != NULL;
}

static void hash_number(struct trace_hash *trace, uint32_t value)
{
    uint8_t bytes[4] = {(uint8_t)value, (uint8_t)(value >> 8),
                        (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    trace_update(trace, bytes, sizeof bytes);
}

static void trace_frame(struct replay *replay, const struct empires_frame *frame)
{
    struct trace_hash *trace = &replay->trace;
    hash_number(trace, frame->status);
    hash_number(trace, frame->wait.reason);
    hash_number(trace, frame->wait.tick);
    hash_number(trace, frame->wait.target);
    hash_number(trace, frame->wait.size);
    hash_number(trace, frame->picture_generation);
    trace_update(trace, frame->indices, 320u * 200u);
    trace_update(trace, frame->rgb6, 256u * 3u);
    hash_number(trace, (uint32_t)frame->event_count);
    for (size_t i = 0; i < frame->event_count; ++i) {
        const struct empires_event *event = &frame->events[i];
        hash_number(trace, event->kind);
        hash_number(trace, event->tick);
        if (event->kind == EMPIRES_CUE_REQUEST) {
            hash_number(trace, (uint32_t)event->value.cue);
        } else {
            const struct game_text_run *text = &event->value.text;
            hash_number(trace, text->role);
            hash_number(trace, (uint32_t)text->x);
            hash_number(trace, (uint32_t)text->y);
            hash_number(trace, (uint32_t)text->width);
            hash_number(trace, (uint32_t)text->height);
            hash_number(trace, text->font);
            hash_number(trace, text->color);
            hash_number(trace, text->palette_index);
            hash_number(trace, (uint32_t)text->length);
            hash_number(trace, (uint32_t)text->revealed);
            trace_update(trace, text->glyphs, text->length);
        }
    }
    ++replay->frames;
    if (frame->status == EMPIRES_WAITING)
        replay->waits_seen |= 1u << frame->wait.reason;
    if (frame->status == EMPIRES_WAITING && frame->wait.reason == GAME_WAIT_CONTENT &&
        frame->wait.target >= 0x1000 && frame->wait.target < 0x1014)
        replay->chamber = frame->wait.target;
}

static bool replay_tick(struct replay *replay, uint32_t tick, bool stop_at_cue)
{
    struct empires_action actions[32];
    size_t count = 0;
    while (replay->next_entry < replay->entry_count && replay->entries[replay->next_entry].tick == tick) {
        if (count == sizeof actions / sizeof actions[0])
            return false;
        actions[count++] = replay->entries[replay->next_entry++].action;
    }
    struct empires_frame previous = {0};
    for (unsigned step = 0; step < 4096; ++step) {
        struct empires_frame frame;
        if (!empires_session_advance(replay->session, tick, actions, count, &frame))
            return false;
        count = 0;
        if (frame.status == EMPIRES_ERROR) {
            fprintf(stderr, "%s\n", frame.error);
            return false;
        }
        if (step && frame.status == EMPIRES_WAITING && !frame.event_count &&
            frame.wait.reason == previous.wait.reason && frame.wait.tick == previous.wait.tick &&
            frame.wait.target == previous.wait.target && frame.wait.size == previous.wait.size &&
            frame.picture_generation == previous.picture_generation)
            return true;
        trace_frame(replay, &frame);
        if (stop_at_cue && frame.status == EMPIRES_WAITING && frame.wait.reason == GAME_WAIT_CUE) {
            replay->stopped = true;
            return true;
        }
        if (frame.status == EMPIRES_FINISHED) {
            replay->finished = true;
            return true;
        }
        previous = frame;
    }
    fputs("recording made too many handoffs at one tick\n", stderr);
    return false;
}

static bool print_replay(struct replay *replay, const char *save_prefix)
{
    uint8_t digest[32];
    def_sha256(replay->trace.block, 32 + replay->trace.used, digest);
    printf("handoffs=%" PRIu32 " finished=%d stopped=%d waits=%02x chamber=%04" PRIx32 " digest=",
           replay->frames, replay->finished, replay->stopped, replay->waits_seen, replay->chamber);
    for (size_t i = 0; i < sizeof digest; ++i)
        printf("%02x", (unsigned)digest[i]);
    for (unsigned record = GAME_SAVE_ACTIVE; record <= GAME_SAVE_TRANSFER; ++record) {
        uint8_t bytes[GAME_SAVE_BYTES];
        if (empires_session_save(replay->session, record, bytes, sizeof bytes)) {
            if (save_prefix) {
                char path[2048];
                if (!save_path(path, sizeof path, save_prefix, record))
                    return false;
                FILE *file = fopen(path, "wb");
                if (!file)
                    return false;
                size_t written = fwrite(bytes, 1, sizeof bytes, file);
                int closed = fclose(file);
                if (written != sizeof bytes || closed != 0)
                    return false;
            }
            char hex[65];
            sha256_hex(bytes, sizeof bytes, hex);
            printf(" save%u=%s", record, hex);
        }
    }
    putchar('\n');
    return true;
}

int main(int argc, char **argv)
{
    bool stop_at_cue = argc == 4 && strcmp(argv[3], "--stop-at-cue") == 0;
    const char *save_prefix = argc == 5 && strcmp(argv[3], "--save-out") == 0 ? argv[4] : NULL;
    if (argc != 3 && argc != 4 && !save_prefix) {
        fprintf(stderr, "usage: %s ASSET_DIRECTORY TAPE [SECOND_TAPE | --stop-at-cue | --save-out PREFIX]\n", argv[0]);
        return 2;
    }
    size_t count = argc == 4 && !stop_at_cue ? 2 : 1;
    struct replay runs[2] = {0};
    bool ok = true;
    uint32_t final_tick = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!open_replay(&runs[i], argv[1], argv[i + 2])) {
            fprintf(stderr, "could not open recording %s\n", argv[i + 2]);
            ok = false;
            break;
        }
        if (runs[i].last_tick > final_tick)
            final_tick = runs[i].last_tick;
    }
    for (uint64_t tick = 0; ok && tick <= final_tick; ++tick) {
        for (size_t i = 0; i < count; ++i) {
            if (!runs[i].finished && !runs[i].stopped && tick <= runs[i].last_tick &&
                !replay_tick(&runs[i], (uint32_t)tick, stop_at_cue)) {
                ok = false;
                break;
            }
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (ok && !print_replay(&runs[i], save_prefix)) {
            fputs("could not write save payload\n", stderr);
            ok = false;
        }
        empires_session_destroy(runs[i].session);
        free(runs[i].entries);
    }
    return ok ? 0 : 1;
}
