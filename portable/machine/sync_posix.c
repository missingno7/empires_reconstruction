#define _POSIX_C_SOURCE 200809L
#include "sync.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

static const uint64_t ns_per_second = 1000000000;

static struct timespec time_split(uint64_t ns)
{
    return (struct timespec){(time_t)(ns / ns_per_second), (long)(ns % ns_per_second)};
}

void sync_mutex_init(sync_mutex *m)
{
    pthread_mutex_t *mutex = malloc(sizeof *mutex);
    if (!mutex || pthread_mutex_init(mutex, NULL)) abort();
    m->impl = mutex;
}

void sync_mutex_destroy(sync_mutex *m)
{
    pthread_mutex_destroy(m->impl);
    free(m->impl);
    m->impl = NULL;
}

void sync_mutex_lock(sync_mutex *m) { pthread_mutex_lock(m->impl); }
void sync_mutex_unlock(sync_mutex *m) { pthread_mutex_unlock(m->impl); }

void sync_cond_init(sync_cond *c)
{
    pthread_cond_t *condition = malloc(sizeof *condition);
    if (!condition || pthread_cond_init(condition, NULL)) abort();
    c->impl = condition;
}

void sync_cond_destroy(sync_cond *c)
{
    pthread_cond_destroy(c->impl);
    free(c->impl);
    c->impl = NULL;
}

void sync_cond_wait(sync_cond *c, sync_mutex *m) { pthread_cond_wait(c->impl, m->impl); }

bool sync_cond_wait_ms(sync_cond *c, sync_mutex *m, uint32_t ms)
{
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    const uint64_t ns = (uint64_t)now.tv_sec * ns_per_second + now.tv_nsec;
    const struct timespec deadline = time_split(ns + (uint64_t)ms * 1000000);
    return pthread_cond_timedwait(c->impl, m->impl, &deadline) == 0;
}

void sync_cond_signal(sync_cond *c) { pthread_cond_signal(c->impl); }
void sync_cond_broadcast(sync_cond *c) { pthread_cond_broadcast(c->impl); }

struct thread_start { sync_thread_fn fn; void *arg; pthread_t handle; };

static void *thread_trampoline(void *arg)
{
    const struct thread_start *start = arg;
    start->fn(start->arg);
    return NULL;
}

bool sync_thread_start(sync_thread *t, sync_thread_fn fn, void *arg)
{
    struct thread_start *start = malloc(sizeof *start);
    if (!start) return false;
    start->fn = fn;
    start->arg = arg;
    if (pthread_create(&start->handle, NULL, thread_trampoline, start)) {
        free(start);
        return false;
    }
    t->impl = start;
    return true;
}

void sync_thread_join(sync_thread *t)
{
    struct thread_start *start = t->impl;
    if (!start) return;
    pthread_join(start->handle, NULL);
    free(start);
    t->impl = NULL;
}

_Noreturn void sync_thread_end(void) { pthread_exit(NULL); }

int16_t sync_load_i16(int16_t *value) { return __atomic_load_n(value, __ATOMIC_SEQ_CST); }
void sync_store_i16(int16_t *value, int16_t next) { __atomic_store_n(value, next, __ATOMIC_SEQ_CST); }

uint64_t sync_now_ns(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * ns_per_second + now.tv_nsec;
}

void sync_sleep_ns(uint64_t ns)
{
    struct timespec time = time_split(ns);
    while (nanosleep(&time, &time) && errno == EINTR) {}
}
