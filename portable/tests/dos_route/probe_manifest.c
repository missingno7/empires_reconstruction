/* Headless probe for the original portable replay manifests and their tick cadence. */
#include "game.h"
#include "trace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t s_selftest_ms, s_dump_interval, s_next_dump, s_start_ticks;
static const char *s_dump_path;
static int s_dump_index;

static uint64_t now_ms(void)
{
    return (uint64_t)((double)game_active_session()->clock.ticks * 1000.0 / TIMER_TICK_HZ);
}

/* --script "ms:scan[:ascii[:hold_ms]],..." injects historical make/break pairs for
 * headless bring-up runs and replay tests.  Each entry fires once the game
 * has been continuously asking for a key (empty polls or blocking waits)
 * for at_ms, i.e. it is idle waiting for the user. */
typedef struct { uint64_t at_ms; uint8_t scan; uint8_t ascii; uint64_t hold_ms; char marker[32]; int repeat; int timed; } script_key;
static uint8_t s_held_scan; static uint64_t s_release_at;
#define SCRIPT_MAX 1024
static script_key s_script[SCRIPT_MAX];
static int s_script_n, s_script_next;


static void parse_script(const char *spec)
{
    while (*spec && s_script_n < SCRIPT_MAX) {
        char *end;
        script_key k;
        memset(&k, 0, sizeof k);
        if (*spec == '@') {                       /* wait for a trace marker */
            size_t n = strcspn(spec + 1, ",");
            if (n >= sizeof k.marker) n = sizeof k.marker - 1;
            memcpy(k.marker, spec + 1, n);
            s_script[s_script_n++] = k;
            spec += 1 + n;
            if (*spec == ',') spec++;
            continue;
        }
        if (*spec == '*') {                       /* repeat until the next marker fires */
            k.repeat = 1;
            spec++;
        }
        if (*spec == '+') {                       /* wall-clock delay, not idle-gated */
            k.timed = 1;
            spec++;
        }
        k.at_ms = (uint64_t)strtoull(spec, &end, 10);
        if (*end != ':') break;
        k.scan = (uint8_t)strtoul(end + 1, &end, 16);
        k.ascii = 0;
        if (*end == ':')
            k.ascii = (uint8_t)strtoul(end + 1, &end, 16);
        if (*end == ':')                          /* hold duration (ms) before the break */
            k.hold_ms = (uint64_t)strtoull(end + 1, &end, 10);
        s_script[s_script_n++] = k;
        spec = (*end == ',') ? end + 1 : end;
    }
    if (*spec)
        fprintf(stderr, "script: %d entries parsed, remaining text ignored: %.40s\n", s_script_n, spec);
}

static void dump_vram_ppm(const char *path)
{
    const struct surface_state *surface = &game_active_session()->surface;
    FILE *file = fopen(path, "wb");
    if (!file) exit(1);
    fprintf(file, "P6\n%d %d\n255\n", GFX_VRAM_W, GFX_VRAM_H);
    for (size_t i = 0; i < sizeof surface->visible; ++i) {
        const uint8_t *rgb6 = surface->palette + surface->visible[i] * 3;
        uint8_t rgb8[3];
        for (int c = 0; c < 3; ++c) rgb8[c] = (uint8_t)((rgb6[c] << 2) | (rgb6[c] >> 4));
        fwrite(rgb8, 1, sizeof rgb8, file);
    }
    if (fclose(file)) exit(1);
}

static void bringup_step(void)
{
    /* Scripted input: an entry fires once the game has been asking for
     * a key (empty polls / blocking waits) continuously for at_ms. */
    {
        static uint64_t idle_since, last_fire, last_ask; static uint32_t last_empty_seen;
        uint64_t now = now_ms();
        if (game_active_session()->keyboard.empty_reads != last_empty_seen || game_active_session()->keyboard.blocked)
            last_ask = now;                 /* the game asked for a key */
        if (now - last_ask > 500)
            idle_since = now;               /* no request for 500 ms: not idle-waiting */
        last_empty_seen = game_active_session()->keyboard.empty_reads;
        /* A marker entry is satisfied when the game emits that trace;
         * a '*' key entry before it keeps firing (when idle) until then. */
        {
            static unsigned seen_seq;
            int cur = s_script_next;
            if (cur < s_script_n && s_script[cur].repeat && cur + 1 < s_script_n &&
                s_script[cur + 1].marker[0])
                cur = cur + 1;              /* look at the marker first */
            if (cur < s_script_n && s_script[cur].marker[0]) {
                unsigned end = empires_trace_seq;
                if (end - seen_seq > EMPIRES_TRACE_RING)
                    seen_seq = end - EMPIRES_TRACE_RING;
                while (seen_seq != end) {
                    const char *m = empires_trace_ring[seen_seq % EMPIRES_TRACE_RING];
                    seen_seq++;
                    if (m && strncmp(m, s_script[cur].marker, strlen(s_script[cur].marker)) == 0) {
                        s_script_next = cur + 1;
                        idle_since = now;
                        last_fire = now;
                        break;
                    }
                }
            }
            if (s_script_next < s_script_n && !s_script[s_script_next].marker[0] &&
                now - (s_script[s_script_next].timed ? last_fire : idle_since) >= s_script[s_script_next].at_ms) {
                const script_key *k = &s_script[s_script_next];
                if (!k->repeat)
                    s_script_next++;
                if (s_held_scan) { input_key_event(s_held_scan, false, 0); s_held_scan = 0; }
                input_key_event(k->scan, true, k->ascii);
                if (k->hold_ms) { s_held_scan = k->scan; s_release_at = now + k->hold_ms; }
                else input_key_event(k->scan, false, 0);
                idle_since = now;
                last_fire = now;
            }
        }
        if (s_held_scan && now >= s_release_at) {
            input_key_event(s_held_scan, false, 0);
            s_held_scan = 0;
        }
    }
    if (s_dump_interval && s_dump_path && now_ms() - s_start_ticks >= s_next_dump) {
        char path[1100];
        snprintf(path, sizeof path, "%s.%03d.ppm", s_dump_path, s_dump_index++);
        dump_vram_ppm(path);
        s_next_dump += s_dump_interval;
    }
}

static void tick(void)
{
    bringup_step();
    if (s_selftest_ms && now_ms() >= s_selftest_ms) {
        dump_vram_ppm(s_dump_path);
        exit(0);
    }
}

int main(int argc, char **argv)
{
    const char *assets = NULL, *saves = NULL;
    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        if (!strcmp(option, "--deterministic")) continue;
        if (i + 1 == argc) return 2;
        const char *value = argv[++i];
        if (!strcmp(option, "--assets")) assets = value;
        else if (!strcmp(option, "--saves")) saves = value;
        else if (!strcmp(option, "--selftest-ms")) s_selftest_ms = strtoull(value, NULL, 10);
        else if (!strcmp(option, "--dump-interval")) s_dump_interval = strtoull(value, NULL, 10);
        else if (!strcmp(option, "--dump-vram")) s_dump_path = value;
        else if (!strcmp(option, "--script")) parse_script(value);
        else if (strcmp(option, "--config")) return 2;
    }
    if (!assets || !saves || !s_dump_path || !s_selftest_ms) return 2;
    resource_set_asset_dir(assets);
    resource_set_save_dir(saves);
    timer_service_set_manual(true);
    timer_set_tick_observer(tick);
    game_main();
    dump_vram_ppm(s_dump_path);
    return 0;
}
