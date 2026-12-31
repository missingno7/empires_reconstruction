#ifndef EMPIRES_KEYBOARD_STATE_H
#define EMPIRES_KEYBOARD_STATE_H

#include "input.h"
#include "sync.h"

enum { KBD_FIFO_CAP = 15 };

struct keyboard_byte {
    uint8_t ascii, scan;
};

struct keyboard_state {
    dos_int up, down, left, right, up_released;
    dos_int chain, control;
    dos_char keypad_aliases;
    struct keyboard_byte fifo[KBD_FIFO_CAP];
    int fifo_head, fifo_count;
    sync_mutex fifo_mutex;
    sync_cond fifo_cond;
    bool fifo_ready;
    volatile uint32_t empty_reads;
    volatile int blocked;
};

#endif
