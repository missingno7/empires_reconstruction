#ifndef EMPIRES_ARCHIVE_FILES_H
#define EMPIRES_ARCHIVE_FILES_H

#include <stddef.h>
#include <stdint.h>

void machine_join_path(char *out, size_t out_sz, const char *dir, const char *name);
int machine_find_file(const char *dir, const char *want, char *out, size_t out_sz);
int machine_read_file(const char *path, uint8_t **out_data, long *out_size);
const char *machine_write_overlay(const char *path, const void *data, size_t size);

#endif
