#include "empires_session.h"

#include <stdio.h>

#ifdef EMPIRES_TEST_HEAP
#include <stdatomic.h>

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void __real_free(void *ptr);

static atomic_int allocations;

void *__wrap_malloc(size_t size)
{
    void *ptr = __real_malloc(size);
    if (ptr)
        ++allocations;
    return ptr;
}

void *__wrap_calloc(size_t count, size_t size)
{
    void *ptr = __real_calloc(count, size);
    if (ptr)
        ++allocations;
    return ptr;
}

void *__wrap_realloc(void *ptr, size_t size)
{
    bool new_block = ptr == NULL;
    void *next = __real_realloc(ptr, size);
    if (new_block && next)
        ++allocations;
    return next;
}

void __wrap_free(void *ptr)
{
    if (ptr)
        --allocations;
    __real_free(ptr);
}
#endif

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

static bool seek_wait(struct empires_session *session, enum game_wait_reason reason)
{
    for (uint32_t tick = 0; tick <= 2400; ++tick) {
        const struct empires_action action = {.kind = tick == 120 ? EMPIRES_USE : EMPIRES_ACCEPT,
                                              .pressed = true};
        size_t count = tick == 120 || tick == 2200 ? 1u : 0u;
        for (unsigned step = 0; step < 300; ++step) {
            struct empires_frame frame;
            if (!empires_session_advance(session, tick, &action, count, &frame) ||
                frame.status != EMPIRES_WAITING)
                return false;
            if (frame.wait.reason == reason)
                return true;
            count = 0;
            if (frame.wait.reason == GAME_WAIT_ACTION || frame.wait.reason == GAME_WAIT_CUE ||
                ((frame.wait.reason == GAME_WAIT_DEADLINE || frame.wait.reason == GAME_WAIT_POLL ||
                  frame.wait.reason == GAME_WAIT_ACTION_OR_DEADLINE) &&
                 frame.wait.target > tick))
                break;
        }
    }
    return false;
}

int main(void)
{
    char archive[1024];
    snprintf(archive, sizeof archive, "%s/AE000.DAT", EMPIRES_ASSET_DIR);
    FILE *asset = fopen(archive, "rb");
    if (!asset)
        return 77;
    fclose(asset);
    const struct empires_session_config config = {.asset_directory = EMPIRES_ASSET_DIR};
    const enum game_wait_reason checkpoints[] = {
        GAME_WAIT_CONTENT, GAME_CONTENT_READY, GAME_WAIT_DEADLINE, GAME_WAIT_POLL,
        GAME_WAIT_ACTION_OR_DEADLINE, GAME_WAIT_ACTION,
    };
    struct empires_session *warmup = empires_session_create(&config);
    if (!warmup)
        return 1;
    empires_session_destroy(warmup);
#ifdef EMPIRES_TEST_HEAP
    const int baseline = allocations;
#endif
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtMemState before, after, difference;
    _CrtMemCheckpoint(&before);
#endif
    for (size_t i = 0; i < sizeof checkpoints / sizeof checkpoints[0]; ++i) {
        struct empires_session *first = empires_session_create(&config);
        struct empires_session *second = empires_session_create(&config);
        bool reached = first && second && seek_wait(first, checkpoints[i]);
        empires_session_destroy(first);
        reached = reached && seek_wait(second, checkpoints[i]);
        empires_session_destroy(second);
        if (!reached) {
            fprintf(stderr, "did not reach wait kind %d\n", (int)checkpoints[i]);
            return 1;
        }
#ifdef EMPIRES_TEST_HEAP
        int leaked = allocations - baseline;
        if (leaked != 0) {
            fprintf(stderr, "%d allocations remain after ending at wait %d\n",
                    leaked, (int)checkpoints[i]);
            return 1;
        }
#endif
    }
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtMemCheckpoint(&after);
    if (_CrtMemDifference(&difference, &before, &after)) {
        _CrtMemDumpStatistics(&difference);
        return 1;
    }
#endif
    return 0;
}
