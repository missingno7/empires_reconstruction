#include "archive_files.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <strings.h>
#endif

static FILE *open_utf8(const char *path, bool write)
{
#ifdef _WIN32
    wchar_t wide[1024];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, 1024)) return NULL;
    return _wfopen(wide, write ? L"wb" : L"rb");
#else
    return fopen(path, write ? "wb" : "rb");
#endif
}

void machine_join_path(char *out, size_t out_sz, const char *dir, const char *name)
{
    size_t len = strlen(dir);
    if (len > 0 && dir[len - 1] != '/' && dir[len - 1] != '\\') {
        snprintf(out, out_sz, "%s/%s", dir, name);
    } else {
        snprintf(out, out_sz, "%s%s", dir, name);
    }
}

/* Case-insensitive directory scan fallback: the historical row names carry
 * a drive prefix ("A:\\AE000.DAT"); the port drops it and looks the file up
 * by name, then case-insensitively if the exact name is not present. */
int machine_find_file(const char *dir, const char *want, char *out, size_t out_sz)
{
#ifdef _WIN32
    char pattern[1024];
    wchar_t pattern_w[1024], want_w[1024];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    snprintf(pattern, sizeof(pattern), "%s\\*", dir);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, pattern, -1, pattern_w, 1024) ||
        !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, want, -1, want_w, 1024)) return -1;
    h = FindFirstFileW(pattern_w, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return -1;
    }
    do {
        if (_wcsicmp(fd.cFileName, want_w) == 0) {
            char name[1024];
            int n = WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, 1024, NULL, NULL);
            FindClose(h);
            if (!n) return -1;
            machine_join_path(out, out_sz, dir, name);
            return 0;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return -1;
#else
    DIR *d = opendir(dir);
    struct dirent *ent;

    if (!d) {
        return -1;
    }
    while ((ent = readdir(d)) != NULL) {
        if (strcasecmp(ent->d_name, want) == 0) {
            machine_join_path(out, out_sz, dir, ent->d_name);
            closedir(d);
            return 0;
        }
    }
    closedir(d);
    return -1;
#endif
}

int machine_read_file(const char *path, uint8_t **out_data, long *out_size)
{
    FILE *f;
    long sz;
    uint8_t *buf;

    f = open_utf8(path, false);
    if (!f) {
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return -1;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return -1;
    }
    buf = (uint8_t *)malloc(sz > 0 ? (size_t)sz : 1);
    if (!buf) {
        fclose(f);
        return -1;
    }
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        free(buf);
        return -1;
    }
    fclose(f);
    *out_data = buf;
    *out_size = sz;
    return 0;
}

const char *machine_write_overlay(const char *path, const void *data, size_t size)
{
    FILE *file = open_utf8(path, true);
    if (!file)
        return "write: cannot create save overlay";
    size_t written = fwrite(data, 1, size, file);
    int closed = fclose(file);
    if (written != size || closed != 0)
        return "write: cannot finish save overlay";
    return NULL;
}
