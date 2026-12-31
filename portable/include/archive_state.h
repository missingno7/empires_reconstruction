#ifndef EMPIRES_ARCHIVE_STATE_H
#define EMPIRES_ARCHIVE_STATE_H

#include "resource.h"

struct archive_image {
    uint8_t *data;
    unsigned record_count;
};

struct archive_state {
    struct archive_image images[3];
    char asset_dir[1024];
    char save_dir[1024];
    resource_save_storage storage;
    resource_failure_fn failure;
    uint8_t *staging;
    uint8_t *record;
    uint8_t *decoded;
    uint8_t *scratch;
    dos_char record_type;
};

#endif
