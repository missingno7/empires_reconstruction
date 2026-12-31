/* Headless observer for the existing C17 core, using MinGW link wrappers.
 * The tape contains original IRQ samples: tick, scan byte, ASCII.
 * Each wrapper calls the ordinary entry point and preserves its result. */
#include "game.h"
#include "sha256.h"

#include <stdio.h>

static FILE *tape;
static unsigned next_tick, next_scan, next_ascii, end_tick;
static int have_input;
static dos_ulong seed;
static dos_ulong projected_random_state;

void __real_gfx_box(dos_int x, dos_int y, dos_int w, dos_int h);
void __real_video_load_palette(const uint8_t *palette);
dos_int __real_keyboard_read_blocking_hotkeys(void);
void __real_cc_srand(dos_uint value);
dos_int __real_cc_rand(void);
void __real_stream_control_block_arm(dos_int cue);
void __real_slot_table_save(void);

static void observe(const char *event, unsigned value, int picture)
{
    printf("{\"event\":\"%s\",\"value\":%u,\"tick\":%lu,"
           "\"node\":%d,\"slot\":%d,\"x\":%d,\"y\":%d,"
           "\"energy\":%d,\"tool\":%d,\"sound_pending\":%d,"
           "\"random_state\":%lu,\"artifacts\":[%u,%u,%u,%u,%u,%u]",
           event, value, (unsigned long)timer_ticks,
           campaign_round_node_cursor, current_slot, cursor_x, cursor_y,
           energy_meter, gb7e, sound_request_count, (unsigned long)projected_random_state,
           b437a[0], b437a[1], b437a[2], b437a[3], b437a[4], b437a[5]);
    if (picture) {
        char visible[65], rows[65], dac[65];
        sha256_hex(gfx_vram, sizeof gfx_vram, visible);
        sha256_hex(g3924[184], 320 * 200, rows);
        sha256_hex(gfx_dac, sizeof gfx_dac, dac);
        printf(",\"visible\":\"%s\",\"rows\":\"%s\",\"dac\":\"%s\"", visible, rows, dac);
    }
    puts("}");
}

void __wrap_gfx_box(dos_int x, dos_int y, dos_int w, dos_int h)
{
    __real_gfx_box(x, y, w, h);
    observe("box", 0, 1);
}

void __wrap_video_load_palette(const uint8_t *palette)
{
    char dac[65];
    __real_video_load_palette(palette);
    sha256_hex(gfx_dac, sizeof gfx_dac, dac);
    printf("{\"event\":\"palette\",\"tick\":%lu,\"dac\":\"%s\"}\n",
           (unsigned long)timer_ticks, dac);
}

dos_int __wrap_keyboard_read_blocking_hotkeys(void)
{
    dos_int key = __real_keyboard_read_blocking_hotkeys();
    observe("read", (unsigned)key, 1);
    return key;
}

dos_ulong __wrap_dosio_bios_ticks(void)
{
    return seed;
}

void __wrap_cc_srand(dos_uint value)
{
    __real_cc_srand(value);
    projected_random_state = value;
    observe("seed", value, 0);
}

dos_int __wrap_cc_rand(void)
{
    dos_int value = __real_cc_rand();
    projected_random_state = projected_random_state * 0x015A4E35u + 1u;
    observe("random", (unsigned)value, 0);
    return value;
}

void __wrap_stream_control_block_arm(dos_int cue)
{
    observe("sound", (unsigned)cue, 0);
    __real_stream_control_block_arm(cue);
}

void __wrap_slot_table_save(void)
{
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
        if (next_scan != 0xe0 && next_scan != 0xe1) {
            observe("irq", next_scan, 1);
            input_key_event((uint8_t)(next_scan & 0x7f), next_scan < 0x80, (uint8_t)next_ascii);
        }
        read_tape();
    }
    if (timer_ticks >= end_tick) {
        observe("limit", 0, 0);
        fclose(tape);
        exit(have_input ? 2 : 0);
    }
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fputs("usage: observe_core ASSETS SAVES TAPE END_TICK SEED\n", stderr);
        return 2;
    }
    tape = fopen(argv[3], "r");
    if (tape == NULL)
        return 2;
    end_tick = (unsigned)strtoul(argv[4], NULL, 10);
    seed = (dos_ulong)strtoul(argv[5], NULL, 10);
    read_tape();

    char *game_args[] = {argv[0], "-V", "-SI", NULL};
    startup_set_args(3, game_args);
    resource_set_asset_dir(argv[1]);
    resource_set_save_dir(argv[2]);
    timer_service_set_manual(true);
    timer_set_tick_observer(tick);
    game_main();
    observe("returned", 0, 0);
    fclose(tape);
    return have_input ? 2 : 0;
}
