/* Headless C17 observer. The legacy tape supplies IRQ ticks and scan bytes.
 * The clock tape also supplies original service boundaries in order.
 * MinGW wrappers keep observations outside the rules' return values. */
#include "game.h"
#include "game_wait.h"
#include "gfx_drivers.h"
#include "material_observer.h"
#include "raycast.h"
#include "sha256.h"

#include <stdio.h>

static FILE *tape;
static unsigned next_tick, next_scan, next_ascii, end_tick;
static int have_input;
static dos_ulong seed;

struct clock_sample {
    char kind[20];
    unsigned tick;
    unsigned value;
    unsigned extent;
};

static struct clock_sample *clock_samples;
static size_t clock_count, clock_cursor;
static const char *wait_done;
static unsigned idle_polls;
static bool watching_cue;
static bool trace_board;
static unsigned beam_boards_checked;
static unsigned beam_reads_checked;
static dos_ulong cue_completed;
static const uint8_t *visible_at_irq;
static const uint8_t *rows_at_irq;
static struct {
    int x, y, w, h;
} copying_box;

enum { SLOT_BYTES = 270 };
struct slot_payload {
    uint8_t bytes[SLOT_BYTES];
    bool present;
    bool stored;
};
static struct slot_payload memory_slots[2];
static const char *memory_save_dir;

static FILE *open_slot(const char *dir, unsigned slot, const char *mode)
{
    char path[2048];
    int n = snprintf(path, sizeof path, "%s/AE000_%03u.rec", dir, slot);
    return n >= 0 && (size_t)n < sizeof path ? fopen(path, mode) : NULL;
}

static const uint8_t *load_slot(void *context, dos_uint index, size_t *size)
{
    struct slot_payload *slots = context;
    if (index < 61 || index > 62 || !slots[index - 61].present)
        return NULL;
    *size = SLOT_BYTES;
    return slots[index - 61].bytes;
}

static int store_slot(void *context, dos_uint index, const uint8_t *data, size_t size)
{
    struct slot_payload *slots = context;
    if (index < 61 || index > 62 || size != SLOT_BYTES)
        return -1;
    struct slot_payload *slot = &slots[index - 61];
    memcpy(slot->bytes, data, size);
    slot->present = slot->stored = true;
    return 0;
}

static void open_memory_saves(const char *dir)
{
    memory_save_dir = dir;
    for (unsigned i = 0; i < 2; ++i) {
        FILE *file = open_slot(dir, i + 61, "rb");
        if (file) {
            size_t n = fread(memory_slots[i].bytes, 1, SLOT_BYTES, file);
            int extra = fgetc(file);
            int failed = ferror(file);
            fclose(file);
            if (n != SLOT_BYTES || extra != EOF || failed) {
                fputs("invalid imported save payload\n", stderr);
                exit(2);
            }
            memory_slots[i].present = true;
        }
    }
    const resource_save_storage storage = {memory_slots, load_slot, store_slot};
    resource_set_save_storage(&storage);
}

static void close_memory_saves(void)
{
    printf("{\"event\":\"material_proof\",\"boards\":%u,\"beam_reads\":%u}\n",
           beam_boards_checked, beam_reads_checked);
    for (unsigned i = 0; i < 2; ++i) {
        if (!memory_slots[i].stored)
            continue;
        FILE *file = open_slot(memory_save_dir, i + 61, "wb");
        if (!file)
            exit(2);
        size_t n = fwrite(memory_slots[i].bytes, 1, SLOT_BYTES, file);
        int closed = fclose(file);
        if (n != SLOT_BYTES || closed != 0)
            exit(2);
    }
}

void raycast_verify_sample(const struct beam_plane *beam, int x, int y, int hit)
{
    if (!beam->ready)
        return;
    int material = beam_plane_read(beam, x, y);
    if (material != hit) {
        fprintf(stderr, "beam material at tick %lu (%d,%d): plane %d, original picture path %d\n",
                (unsigned long)timer_ticks, x, y, material, hit);
        exit(3);
    }
    ++beam_reads_checked;
}

void raycast_verify_board(const struct beam_plane *beam)
{
    if (!beam->ready)
        return;
    for (int row = 0; row < BEAM_BOARD_HEIGHT; ++row) {
        int y = BEAM_BOARD_TOP + row;
        for (int col = 0; col < BEAM_BOARD_WIDTH; ++col) {
            int x = BEAM_BOARD_LEFT + col;
            int expected = beam_material_from_index(g3924[y + 184][x]);
            if (beam->cells[row][col] != expected) {
                fprintf(stderr, "board material at tick %lu node %d (%d,%d): plane %u, picture %d\n",
                        (unsigned long)timer_ticks, campaign_round_node_cursor, x, y,
                        (unsigned)beam->cells[row][col], expected);
                exit(3);
            }
        }
    }
    ++beam_boards_checked;
}

void __real_gfx_box(dos_int x, dos_int y, dos_int w, dos_int h);
void __real_gfx_blit_bitmap(dos_int x, dos_int y, const uint8_t *bitmap);
void __real_gfx_copy_rect(dos_int x, dos_int y, const uint8_t *bitmap, dos_int flip);
void __real_video_load_palette(const uint8_t *palette);
dos_int __real_keyboard_read_blocking_hotkeys(void);
dos_int __real_keyboard_poll_nonblocking(void);
void __real_timer_deadline_arm(dos_int ticks);
void __real_timer_deadline_wait(void);
void __real_timer_wait_ticks(dos_int ticks);
dos_int __real_timer_deadline_reached(void);
dos_ulong __real_timer_poll_until(dos_ulong target);
bool __real_input_action_held(game_action action);
static uint32_t observed_random_state;
void __real_game_random_seed(struct game_random *random, uint16_t value);
uint16_t __real_game_random_next(struct game_random *random);
void __real_slot_table_save(void);

static void observe(const char *event, unsigned value, int picture)
{
    printf("{\"event\":\"%s\",\"value\":%u,\"tick\":%lu,"
           "\"node\":%d,\"slot\":%d,\"x\":%d,\"y\":%d,"
           "\"energy\":%d,\"tool\":%d,\"sound_pending\":%d,"
           "\"random_state\":%lu,\"artifacts\":[%u,%u,%u,%u,%u,%u]",
           event, value, (unsigned long)timer_ticks,
           campaign_round_node_cursor, current_slot, cursor_x, cursor_y,
           energy_meter, gb7e, sound_request_count, (unsigned long)observed_random_state,
           b437a[0], b437a[1], b437a[2], b437a[3], b437a[4], b437a[5]);
    if (picture) {
        char visible[65], rows[65], dac[65];
        sha256_hex(visible_at_irq ? visible_at_irq : gfx_vram, sizeof gfx_vram, visible);
        sha256_hex(rows_at_irq ? rows_at_irq : g3924[184], 320 * 200, rows);
        sha256_hex(gfx_dac, sizeof gfx_dac, dac);
        printf(",\"visible\":\"%s\",\"rows\":\"%s\",\"dac\":\"%s\"", visible, rows, dac);
    }
    puts("}");
}

static void advance_to(unsigned tick)
{
    if (timer_ticks > tick) {
        fprintf(stderr, "clock boundary is in the past: %lu > %u\n", (unsigned long)timer_ticks, tick);
        exit(3);
    }
    while (timer_ticks < tick) {
        timer_service_tick();
        if (watching_cue && !sound_cue_pending()) {
            watching_cue = false;
            cue_completed = timer_ticks;
        }
    }
}

static void scan(unsigned value, unsigned ascii)
{
    if (value != 0xe0 && value != 0xe1) {
        observe("irq", value, 1);
        input_key_event((uint8_t)(value & 0x7f), value < 0x80, (uint8_t)ascii);
    }
}

/* A VGA IRQ at the overlay's REP MOVSB sees the already copied prefix.
 * Build that snapshot from the core's pixels and the recorded destination. */
static void scan_during_box(unsigned value)
{
    int di = (int)(value >> 16);
    int dest = di - (copying_box.y * GFX_VRAM_W + copying_box.x);
    int full_rows = dest / GFX_VRAM_W;
    int partial = dest % GFX_VRAM_W;
    if (dest < 0 || !copying_box.h || full_rows > copying_box.h || partial > copying_box.w ||
        (full_rows == copying_box.h && (partial || copying_box.w != GFX_VRAM_W))) {
        fprintf(stderr, "clock boundary %zu: VGA destination %u outside core box\n",
                clock_cursor, (unsigned)di);
        exit(3);
    }
    uint8_t visible[sizeof gfx_vram];
    memcpy(visible, gfx_vram, sizeof visible);
    for (int r = 0; r < full_rows + (partial != 0); ++r) {
        int y = copying_box.y + r;
        int copied = r < full_rows ? copying_box.w : partial;
        memcpy(visible + y * GFX_VRAM_W + copying_box.x, g3924[y] + copying_box.x, (size_t)copied);
    }
    visible_at_irq = visible;
    scan(value & 0xffu, (value >> 8) & 0xffu);
    visible_at_irq = NULL;
}

static const char *boundary_ahead(size_t skip)
{
    size_t i = clock_cursor;
    for (; i < clock_count; ++i) {
        if (strcmp(clock_samples[i].kind, "irq") != 0 &&
            strcmp(clock_samples[i].kind, "irq_box") != 0) {
            if (skip == 0)
                return clock_samples[i].kind;
            --skip;
        }
    }
    return "end";
}

static const char *next_boundary(void)
{
    return boundary_ahead(0);
}

static unsigned clock_point(const char *kind)
{
    while (clock_cursor < clock_count) {
        const struct clock_sample *sample = &clock_samples[clock_cursor++];
        if (strcmp(sample->kind, "irq") == 0) {
            advance_to(sample->tick);
            scan(sample->value & 0xffu, sample->value >> 8);
            continue;
        }
        if (strcmp(sample->kind, "irq_box") == 0) {
            advance_to(sample->tick);
            scan_during_box(sample->value);
            continue;
        }
        if (strcmp(sample->kind, "end") == 0) {
            advance_to(sample->tick);
            observe("limit", 0, 0);
            close_memory_saves();
            exit(0);
        }
        if (strcmp(sample->kind, kind) != 0) {
            fprintf(stderr, "clock boundary %zu: core %s, DOS %s at %u\n",
                    clock_cursor, kind, sample->kind, sample->tick);
            exit(3);
        }
        advance_to(sample->tick);
        idle_polls = 0;
        return sample->value;
    }
    fprintf(stderr, "clock tape ended before %s\n", kind);
    exit(3);
}

static void expect_value(const char *kind, unsigned actual, unsigned expected)
{
    if (actual != expected) {
        fprintf(stderr, "clock boundary %zu: %s core %u, DOS %u\n",
                clock_cursor, kind, actual, expected);
        exit(3);
    }
}

void route_board_probe(bool vertical, const uint8_t *start, unsigned count)
{
    if (!trace_board)
        return;
    const char *kind = vertical ? "board_vertical" : "board_horizontal";
    clock_point(kind);
    unsigned stride = vertical ? 38 : 1;
    unsigned offset = (unsigned)((uintptr_t)start - (uintptr_t)g43b4);
    printf("{\"event\":\"%s\",\"tick\":%lu,\"offset\":%u,\"stride\":%u,\"samples\":\"",
           kind, (unsigned long)timer_ticks, offset, stride);
    for (unsigned i = 0; i < count; ++i)
        printf("%02x", (unsigned)start[i * stride]);
    puts("\"}");
}

static void clock_cue_wait(void)
{
    watching_cue = sound_cue_pending();
    cue_completed = timer_ticks;
    clock_point("sound_done");
    if (watching_cue) {
        fputs("core cue still pending at DOS completion\n", stderr);
        exit(3);
    }
    expect_value("sound_done", cue_completed, timer_ticks);
    observe("sound_done", 0, 0);
}

static void observe_drain(bool consumed, dos_uint word)
{
    if (consumed) {
        if (clock_samples)
            expect_value("drain", word, clock_point("drain"));
        observe("drain", word, 1);
    } else if (clock_samples && strcmp(next_boundary(), "key_ready") == 0
               && strcmp(boundary_ahead(1), "drain") == 0) {
        clock_point("key_ready");
    }
}

void __wrap_timer_deadline_arm(dos_int ticks)
{
    if (clock_samples)
        expect_value("arm", (unsigned)(dos_uint)ticks, clock_point("arm"));
    __real_timer_deadline_arm(ticks);
}

void __wrap_timer_wait_ticks(dos_int ticks)
{
    if (clock_samples) {
        expect_value("delay", (unsigned)(dos_uint)ticks, clock_point("delay"));
        wait_done = "delay_done";
    }
    __real_timer_wait_ticks(ticks);
}

void __wrap_timer_deadline_wait(void)
{
    if (clock_samples) {
        clock_point("wait");
        wait_done = "wait_done";
    }
    __real_timer_deadline_wait();
}

static void clock_host_wait(void *context, const struct game_wait_request *request)
{
    (void)context;
    switch (request->reason) {
    case GAME_WAIT_DEADLINE: {
        dos_ulong expected = request->tick < request->target ? request->target : request->tick;
        clock_point(wait_done);
        expect_value(wait_done, expected, timer_ticks);
        break;
    }
    case GAME_WAIT_CUE:
        clock_cue_wait();
        break;
    case GAME_WAIT_CONTENT:
        expect_value("load", request->target, clock_point("load"));
        break;
    case GAME_CONTENT_READY:
        expect_value("load_done", request->size, clock_point("load_done"));
        break;
    case GAME_WAIT_ACTION:
        break; /* The read wrapper already delivered the recorded BIOS key. */
    }
}

dos_int __wrap_timer_deadline_reached(void)
{
    if (!clock_samples)
        return __real_timer_deadline_reached();
    const char *next = next_boundary();
    if (strcmp(next, "deadline_due") == 0 || strcmp(next, "end") == 0) {
        clock_point("deadline_due");
        expect_value("deadline_due", gc0d0, timer_ticks);
    } else if (++idle_polls > 1024) {
        fprintf(stderr, "clock poll stalled before DOS boundary %s\n", next);
        exit(3);
    }
    return timer_ticks >= gc0d0;
}

dos_ulong __wrap_timer_poll_until(dos_ulong target)
{
    if (!clock_samples)
        return __real_timer_poll_until(target);
    expect_value("intro_due", target, clock_point("intro_due"));
    return timer_ticks;
}

bool __wrap_input_action_held(game_action action)
{
    if (!clock_samples)
        return __real_input_action_held(action);
    unsigned expected = clock_point("action");
    bool held = __real_input_action_held(action);
    expect_value("action", ((unsigned)action << 1) | (unsigned)held, expected);
    return held;
}

dos_int __wrap_keyboard_poll_nonblocking(void)
{
    if (clock_samples && strcmp(next_boundary(), "key_ready") == 0) {
        unsigned word = clock_point("key_ready");
        dos_int key = __real_keyboard_poll_nonblocking();
        expect_value("key_ready", (unsigned)key, (word & 0xffu) ? word & 0xffu : 0x100u | (word >> 8));
        return key;
    }
    return __real_keyboard_poll_nonblocking();
}

void __wrap_gfx_box(dos_int x, dos_int y, dos_int w, dos_int h)
{
    if (clock_samples) {
        copying_box.x = x;
        copying_box.y = y;
        copying_box.w = w;
        copying_box.h = h;
        clock_point("box");
        copying_box.h = 0;
    }
    __real_gfx_box(x, y, w, h);
    observe("box", 0, 1);
}

static const struct clock_sample *pending_draw_irq(const char *kind)
{
    if (clock_cursor < clock_count && strcmp(clock_samples[clock_cursor].kind, kind) == 0)
        return &clock_samples[clock_cursor];
    return NULL;
}

static void consume_draw_irq(const struct clock_sample *sample)
{
    ++clock_cursor;
    advance_to(sample->tick);
    scan(sample->value & 0xffu, (sample->value >> 8) & 0xffu);
}

void __wrap_gfx_blit_bitmap(dos_int x, dos_int y, const uint8_t *bitmap)
{
    const struct clock_sample *sample = pending_draw_irq("irq_bitmap");
    if (sample) {
        unsigned dest = sample->value >> 16;
        int row = (int)(dest / GFX_VRAM_W);
        int col = (int)(dest % GFX_VRAM_W);
        int end = y + bitmap[0x21];
        /* This decode targets the unpublished front work rows only. Its
         * progress cannot affect either of the two IRQ snapshot planes. */
        if (row >= y && row < end && end <= 184 && col >= x &&
            (unsigned)end == sample->extent >> 16 &&
            (unsigned)(x + 2 * bitmap[0x20]) == (sample->extent & 0xffffu))
            consume_draw_irq(sample);
    }
    __real_gfx_blit_bitmap(x, y, bitmap);
}

void __wrap_gfx_copy_rect(dos_int x, dos_int y, const uint8_t *bitmap, dos_int flip)
{
    const struct clock_sample *sample = pending_draw_irq("irq_sprite");
    struct vga_copy_clip clip;
    if (!sample || flip || !vga_copy_rect_clip(x, y, bitmap, flip, g94, g96, g98, g9a, &clip)) {
        __real_gfx_copy_rect(x, y, bitmap, flip);
        return;
    }
    unsigned dest = sample->value >> 16;
    int row = 184 + (int)(dest / GFX_VRAM_W);
    int col = (int)(dest % GFX_VRAM_W);
    int start = 2 * clip.col;
    int width = 2 * clip.cx;
    if (clip.yv < 184 || row < clip.yv || row >= clip.yv + clip.dxr ||
        col < start || col > start + width ||
        (unsigned)(clip.yv + clip.dxr) != sample->extent >> 16 ||
        (unsigned)(start + width) != (sample->extent & 0xffffu)) {
        __real_gfx_copy_rect(x, y, bitmap, flip);
        return;
    }
    uint8_t rows[320 * 200];
    memcpy(rows, g3924[184], sizeof rows);
    __real_gfx_copy_rect(x, y, bitmap, flip);
    for (int yv = clip.yv; yv <= row; ++yv) {
        int copied = yv < row ? width : col - start;
        memcpy(rows + (yv - 184) * 320 + start, g3924[yv] + start, (size_t)copied);
    }
    rows_at_irq = rows;
    consume_draw_irq(sample);
    rows_at_irq = NULL;
}

void __wrap_video_load_palette(const uint8_t *palette)
{
    char dac[65];
    if (clock_samples)
        clock_point("palette");
    __real_video_load_palette(palette);
    sha256_hex(gfx_dac, sizeof gfx_dac, dac);
    printf("{\"event\":\"palette\",\"tick\":%lu,\"dac\":\"%s\"}\n",
           (unsigned long)timer_ticks, dac);
}

dos_int __wrap_keyboard_read_blocking_hotkeys(void)
{
    if (clock_samples) {
        clock_point("key_wait");
        clock_point("read");
        if (__real_keyboard_poll_nonblocking() == 0) {
            fputs("DOS read completed with an empty core FIFO\n", stderr);
            exit(3);
        }
    }
    dos_int key = __real_keyboard_read_blocking_hotkeys();
    observe("read", (unsigned)key, 1);
    return key;
}

dos_ulong __wrap_dosio_bios_ticks(void)
{
    return seed;
}

void __wrap_game_random_seed(struct game_random *random, uint16_t value)
{
    __real_game_random_seed(random, value);
    observed_random_state = random->state;
    observe("seed", value, 0);
}

uint16_t __wrap_game_random_next(struct game_random *random)
{
    if (clock_samples)
        clock_point("random");
    uint16_t value = __real_game_random_next(random);
    observed_random_state = random->state;
    observe("random", value, 0);
    return value;
}

static void observe_sound_request(dos_int cue)
{
    observe("sound", (unsigned)cue, 0);
}

static void observe_ray(int16_t x, int16_t y, uint8_t index, uint8_t hit)
{
    printf("{\"event\":\"ray_pixel\",\"tick\":%lu,\"ray_x\":%d,\"ray_y\":%d,\"value\":%u}\n"
           "{\"event\":\"ray_hit\",\"tick\":%lu,\"ray_x\":%d,\"ray_y\":%d,\"value\":%u}\n",
           (unsigned long)timer_ticks, x, y, (unsigned)index,
           (unsigned long)timer_ticks, x, y, (unsigned)hit);
}

void __wrap_slot_table_save(void)
{
    if (clock_samples)
        clock_point("save");
    observe("save", 0, 0);
    __real_slot_table_save();
}

static void read_tape(void)
{
    int fields = fscanf(tape, "%u %u %u", &next_tick, &next_scan, &next_ascii);
    if (fields != 3 && fields != EOF)
        exit(2);
    have_input = fields == 3;
}

static void tick(void)
{
    while (have_input && next_tick <= timer_ticks) {
        scan(next_scan, next_ascii);
        read_tape();
    }
    if (timer_ticks >= end_tick) {
        observe("limit", 0, 0);
        fclose(tape);
        close_memory_saves();
        exit(have_input ? 2 : 0);
    }
}

static int read_clock(void)
{
    static const size_t capacity = 32768;
    clock_samples = calloc(capacity, sizeof *clock_samples);
    if (!clock_samples)
        return 0;
    while (clock_count < capacity) {
        struct clock_sample *entry = &clock_samples[clock_count];
        int fields = fscanf(tape, "%19s %u %u %u", entry->kind, &entry->tick, &entry->value, &entry->extent);
        if (fields == EOF)
            return clock_count > 0;
        if (fields != 4 || (clock_count && entry->tick < clock_samples[clock_count - 1].tick))
            return 0;
        if (strncmp(entry->kind, "board_", 6) == 0)
            trace_board = true;
        ++clock_count;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 6 || argc > 8) {
        fputs("usage: observe_core ASSETS SAVES TAPE END_TICK SEED [--clock] [--memory-saves]\n", stderr);
        return 2;
    }
    bool use_clock = false;
    for (int i = 6; i < argc; ++i) {
        if (strcmp(argv[i], "--clock") == 0)
            use_clock = true;
        else if (strcmp(argv[i], "--memory-saves") == 0)
            open_memory_saves(argv[2]);
        else
            return 2;
    }
    tape = fopen(argv[3], "r");
    if (tape == NULL)
        return 2;
    end_tick = (unsigned)strtoul(argv[4], NULL, 10);
    seed = (dos_ulong)strtoul(argv[5], NULL, 10);
    if (use_clock) {
        if (!read_clock())
            return 2;
        game_host_set_wait_handler(clock_host_wait, NULL);
    } else {
        read_tape();
        timer_set_tick_observer(tick);
    }

    char *game_args[] = {argv[0], "-V", "-SI", NULL};
    startup_set_args(3, game_args);
    resource_set_asset_dir(argv[1]);
    resource_set_save_dir(argv[2]);
    timer_service_set_manual(true);
    sound_set_request_observer(observe_sound_request);
    raycast_set_sample_observer(observe_ray);
    input_set_drain_observer(observe_drain);
    game_main();
    observe("returned", 0, 0);
    fclose(tape);
    close_memory_saves();
    return have_input || (clock_samples && clock_cursor != clock_count) ? 2 : 0;
}
