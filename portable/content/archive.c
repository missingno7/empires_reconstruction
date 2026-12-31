/* archive.c -- portable AE000/AE001/AE002 archive access, a semantic
 * transcription of src/RESOURCE.C's resource_file_open/resource_load_record
 * family plus F_6771/F_67DC (sprite_sheet_decode_sequential/indexed).  See
 * portable/include/resource.h for the public contract and staging layout.
 *
 * Unlike the historical loader (which reopens the data file and seeks for
 * every record, retrying through a modal dialog on failure), the port loads
 * each ~230-380 KB archive into memory once and indexes it directly; the
 * *decode* side (the byte-truncation quirks, the flag/type dispatch order)
 * is kept exact.
 */
#include "resource.h"
#include "decode.h"
#include "archive_files.h"
#include "game_session.h"
#include "game_alloc.h"
#include "game_wait.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const kArchiveNames[3] = { "AE000.DAT", "AE001.DAT", "AE002.DAT" };
static const uint32_t kArchiveStamps[3] = { 360u, 528u, 32u }; /* ga52[dir] */

/* ---- Failure hook ------------------------------------------------------ */
static void default_failure_handler(int dir, const char *what)
{
    fprintf(stderr, "resource: directory %d: %s\n", dir, what);
    exit(1);
}

static void report_failure(int dir, const char *what)
{
    resource_failure_fn handler = game_active_session()->archive.failure;
    (handler ? handler : default_failure_handler)(dir, what);
}

void resource_set_failure_handler(resource_failure_fn fn)
{
    game_active_session()->archive.failure = fn;
}

/* ---- Asset directory / file lookup ------------------------------------ */
void resource_set_asset_dir(const char *dir)
{
    struct archive_state *archive = &game_active_session()->archive;
    if (!dir || !*dir) {
        dir = ".";
    }
    strncpy(archive->asset_dir, dir, sizeof(archive->asset_dir) - 1);
    archive->asset_dir[sizeof(archive->asset_dir) - 1] = '\0';
}

static void apply_save_overlays(struct archive_state *archive, int dir);

int resource_archive_open(int dir)
{
    struct archive_state *archive = &game_active_session()->archive;
    const char *asset_dir = archive->asset_dir[0] ? archive->asset_dir : ".";
    char path[1024];
    uint8_t *data = NULL;
    long size = 0;
    uint32_t stamp;

    if (dir < 0 || dir > 2) {
        return -1;
    }

    machine_join_path(path, sizeof(path), asset_dir, kArchiveNames[dir]);
    if (machine_read_file(path, &data, &size) != 0) {
        if (machine_find_file(asset_dir, kArchiveNames[dir], path, sizeof(path)) != 0) {
            return -1;
        }
        if (machine_read_file(path, &data, &size) != 0) {
            return -1;
        }
    }

    if (size < 4) {
        free(data);
        return -1;
    }
    stamp = dos_rd32(data);
    if (stamp != kArchiveStamps[dir]) {
        free(data);
        return -1;
    }

    /* table[0] == 4*N; record i spans [table[i], table[i+1]) for
     * i = 0..N-2, so there are N-1 records. */
    free(archive->images[dir].data);
    archive->images[dir] = (struct archive_image){data, stamp / 4u - 1u};
    apply_save_overlays(archive, dir);
    return 0;
}

/* ---- Save-slot persistence (src/RESOURCE.C resource_file_write_record) --
 * Historically slot_table_save() wrote the two slot tables straight INTO
 * the archive record payload on the (writable) Artifacts Disk: lseek to
 * table[slot] + 2, write length - 2 bytes.  The port never mutates the
 * archives: each written record becomes an overlay file
 * <savedir>/AE00d_NNN.rec holding the payload, applied over the in-memory
 * image when the archive is opened, so resource_load_record sees exactly
 * the bytes the historical code would have read back. */
void resource_set_save_storage(const resource_save_storage *storage)
{
    game_active_session()->archive.storage = storage ? *storage : (resource_save_storage){0};
}

void resource_set_save_dir(const char *dir)
{
    struct archive_state *archive = &game_active_session()->archive;
    if (!dir || !*dir)
        dir = ".";
    strncpy(archive->save_dir, dir, sizeof(archive->save_dir) - 1);
    archive->save_dir[sizeof(archive->save_dir) - 1] = '\0';
}

static void overlay_path(const struct archive_state *archive, char *out, size_t out_sz,
                         int dir, unsigned index)
{
    char name[32];
    snprintf(name, sizeof name, "AE00%d_%03u.rec", dir, index);
    machine_join_path(out, out_sz, archive->save_dir[0] ? archive->save_dir : ".", name);
}

static void apply_save_overlays(struct archive_state *archive, int dir)
{
    struct archive_image *a = &archive->images[dir];
    unsigned i;
    for (i = 0; i < a->record_count; i++) {
        char path[1024];
        uint8_t *bytes = NULL;
        long n = 0;
        uint32_t o1 = dos_rd32(a->data + 4u * i);
        uint32_t o2 = dos_rd32(a->data + 4u * (i + 1u));
        if (archive->storage.load) {
            size_t size = 0;
            dos_uint key = (dos_uint)(((unsigned)dir << 12) | i);
            const uint8_t *payload = archive->storage.load(archive->storage.context, key, &size);
            if (payload && o2 >= o1 + 2u && size == o2 - o1 - 2u)
                memcpy(a->data + o1 + 2u, payload, size);
            continue;
        }
        overlay_path(archive, path, sizeof path, dir, i);
        if (machine_read_file(path, &bytes, &n) != 0)
            continue;
        if (o2 >= o1 + 2u && (uint32_t)n == o2 - o1 - 2u)
            memcpy(a->data + o1 + 2u, bytes, (size_t)n);
        else
            fprintf(stderr, "resource: ignoring overlay %s (size %ld, record payload %lu)\n",
                    path, n, (unsigned long)(o2 - o1 - 2u));
        free(bytes);
    }
}

int resource_file_write_record(dos_uint index, const void *data)
{
    struct archive_state *archive = &game_active_session()->archive;
    dos_uint group = (dos_uint)(index >> 12);
    dos_uint slot = (dos_uint)(index & 0xfffu);
    struct archive_image *a;
    uint32_t o1, o2;
    dos_int length;
    char path[1024];

    if (group > 2u || (!archive->images[group].data && resource_archive_open((int)group) != 0)) {
        report_failure((int)group, "write: archive not open");
        return -1;
    }
    a = &archive->images[group];
    if (slot >= a->record_count) {
        report_failure((int)group, "write: record index out of range");
        return -1;
    }
    o1 = dos_rd32(a->data + 4u * slot);
    o2 = dos_rd32(a->data + 4u * (slot + 1u));
    length = dos_i16((int32_t)(o2 - o1));      /* `int length = second - first;` */
    if (length < 2)
        return -1;
    size_t size = (size_t)(length - 2);
    if (archive->storage.store) {
        if (archive->storage.store(archive->storage.context, index, data, size) != 0) {
            report_failure((int)group, "write: save storage rejected payload");
            return -1;
        }
        memcpy(a->data + o1 + 2u, data, size);
        return 0;
    }
    overlay_path(archive, path, sizeof path, (int)group, slot);
    const char *failure = machine_write_overlay(path, data, size);
    if (failure) {
        report_failure((int)group, failure);
        return -1;
    }
    memcpy(a->data + o1 + 2u, data, size);
    return 0;
}

const uint8_t *resource_record_raw(int dir, unsigned index, uint32_t *len)
{
    const struct archive_image *a;
    uint32_t o1, o2;

    if (dir < 0 || dir > 2) {
        return NULL;
    }
    a = &game_active_session()->archive.images[dir];
    if (!a->data || index >= a->record_count) {
        return NULL;
    }
    o1 = dos_rd32(a->data + 4u * (uint32_t)index);
    o2 = dos_rd32(a->data + 4u * ((uint32_t)index + 1u));
    if (len) {
        *len = o2 - o1; /* full 32-bit end-start, no truncation */
    }
    return a->data + o1;
}

unsigned resource_record_count(int dir)
{
    if (dir < 0 || dir > 2) {
        return 0;
    }
    return game_active_session()->archive.images[dir].record_count;
}

void resource_archives_close(void)
{
    struct archive_state *archive = &game_active_session()->archive;
    for (size_t i = 0; i < sizeof archive->images / sizeof archive->images[0]; ++i) {
        free(archive->images[i].data);
        archive->images[i] = (struct archive_image){0};
    }
}

/* ---- Staging block (src/PLAYERSL.C ui_gfx_alloc) ----------------------- */
void resource_staging_init(void)
{
    struct archive_state *archive = &game_active_session()->archive;
    if (archive->staging) {
        return;
    }
    archive->staging = malloc(UI_GFX_BLOCK_BYTES);
    if (!archive->staging) {
        report_failure(-1, "staging block allocation failure");
        return;
    }
    archive->record = archive->staging + UI_GFX_BLOB_OFFSET;
    archive->decoded = archive->staging + UI_GFX_SHADOW_A_OFFSET;
    archive->scratch = archive->staging + UI_GFX_SHADOW_B_OFFSET;
}

void resource_staging_shutdown(void)
{
    struct archive_state *archive = &game_active_session()->archive;
    free(archive->staging);
    archive->staging = NULL;
    archive->record = NULL;
    archive->decoded = NULL;
    archive->scratch = NULL;
}

/* ---- F_6771 -- sprite_sheet_decode_sequential -------------------------- */
/* `for(i=0;i<n;){q=p+i;if(*q!=0x47)break; ...; i+=q[34]*q[35]+36;}` -- the
 * step is TC 2.0 `int` (16-bit) arithmetic on two unsigned chars: the
 * product can exceed 32767 and wrap as a signed 16-bit value before the
 * +36 and the addition into `i`. */
static void sprite_sheet_decode_sequential(uint8_t *p, dos_uint n)
{
    dos_uint i;

    for (i = 0; i < n;) {
        uint8_t *q = p + i;
        dos_int step;

        if (*q != 0x47) {
            break;
        }
        if (game_active_session()->surface.display == 2) {
            sprite_decode_4bpp_mode13h(q + 2);
        } else {
            sprite_decode_4bpp_planar(q + 2);
        }
        step = dos_add16(dos_mul16((dos_int)q[34], (dos_int)q[35]), 36);
        i = dos_uadd16(i, dos_u16(step));
    }
}

/* ---- F_67DC -- sprite_sheet_decode_indexed ------------------------------ */
/* `t=(unsigned *)p; n=(*t>>1)-1; for(...){q=p+*t;t++; ...}` -- t walks a
 * table of little-endian 16-bit offsets at the front of p; read via
 * dos_rd16 rather than reinterpreting p as uint16_t* (dos_types.h: never
 * reinterpret buffers through wider pointer types). */
static void sprite_sheet_decode_indexed(uint8_t *p)
{
    dos_int i, n;
    dos_uint t_off;

    n = dos_i16((int32_t)(dos_rd16(p) >> 1) - 1);
    t_off = 0;
    for (i = 0; i < n; i++) {
        dos_uint off = dos_rd16(p + t_off);
        uint8_t *q = p + off;

        t_off = dos_uadd16(t_off, 2);
        if (*q == 0x47) {
            if (game_active_session()->surface.display == 2) {
                sprite_decode_4bpp_mode13h(q + 2);
            } else {
                sprite_decode_4bpp_planar(q + 2);
            }
        }
    }
}

/* ---- F_656C -- resource_load_record ------------------------------------ */
static dos_int load_record(dos_uint packed)
{
    struct archive_state *archive = &game_active_session()->archive;
    dos_uint d = (dos_uint)(packed >> 12);
    dos_uint p = (dos_uint)(packed & 0xfffu);
    const struct archive_image *a;
    uint32_t o1, o2;
    dos_int s;
    dos_uint copy_len;
    dos_char fl;

    if (d > 2u) {
        report_failure((int)d, "invalid directory index");
        return 0;
    }
    if (!archive->images[d].data) {
        if (resource_archive_open((int)d) != 0) {
            report_failure((int)d, "resource_archive_open failed");
            return 0;
        }
    }
    a = &archive->images[d];
    if (p >= a->record_count) {
        report_failure((int)d, "record index out of range");
        return 0;
    }

    if (getenv("EMPIRES_TRACE"))
        fprintf(stderr, "[res] load %u:%u\n", (unsigned)d, (unsigned)p);
    o1 = dos_rd32(a->data + 4u * (uint32_t)p);
    o2 = dos_rd32(a->data + 4u * ((uint32_t)p + 1u));
    /* `s = (int)o2 - (int)o1` -- 16-bit subtraction of the two longs'
     * truncated low words (dos_types.h cites this exact site). */
    s = dos_sub16(dos_i16((int32_t)o2), dos_i16((int32_t)o1));
    copy_len = dos_u16(s);

    /* read(slot_file_handle, ui_gfx_blob, s) -- ui_gfx_blob[0..1] becomes
     * the header, and ui_gfx_blob+2 == ui_gfx_shadow_a (see resource.h),
     * so this one copy populates both. */
    memcpy(archive->record, a->data + o1, copy_len);

    archive->record_type = (dos_char)archive->record[0];
    fl = (dos_char)archive->record[1];
    s = dos_sub16(s, 2);

    if ((fl & 2) && (fl & 1)) {
        s = (dos_int)lz_decompress(archive->decoded, archive->scratch, dos_u16(s));
        s = (dos_int)rle_packbits_decode(archive->scratch, archive->decoded, dos_u16(s));
    } else if (fl & 2) {
        s = (dos_int)lz_decompress(archive->decoded, archive->scratch, dos_u16(s));
        memmove(archive->decoded, archive->scratch, dos_u16(s));
    } else if (fl & 1) {
        s = (dos_int)rle_packbits_decode(archive->decoded, archive->scratch, dos_u16(s));
        memmove(archive->decoded, archive->scratch, dos_u16(s));
    }

    if (game_active_session()->surface.display != 5) {
        switch (archive->record_type) {
        case 0x47:
            if (game_active_session()->surface.display == 2) {
                sprite_decode_4bpp_mode13h(archive->decoded);
            } else {
                sprite_decode_4bpp_planar(archive->decoded);
            }
            break;
        case 0:
            sprite_sheet_decode_sequential(archive->decoded, dos_u16(s));
            break;
        case 1:
            sprite_sheet_decode_indexed(archive->decoded);
            break;
        default:
            break;
        }
    }

    return s;
}

dos_int resource_load_record(dos_uint packed)
{
    game_host_wait(GAME_WAIT_CONTENT, packed);
    dos_int size = load_record(packed);
    game_host_content_ready(packed, (dos_uint)size);
    return size;
}

/* ---- F_684A -- resource_load_record_alloc ------------------------------ */
void resource_load_record_alloc(dos_int packed, uint8_t **pp)
{
    dos_int n = resource_load_record((dos_uint)packed);
    dos_uint len = dos_u16(n);
    uint8_t *buf = game_alloc(len > 0 ? (size_t)len : 1);

    if (!buf) {
        report_failure((int)((dos_uint)packed >> 12), "resource_load_record_alloc allocation failure");
        *pp = NULL;
        return;
    }
    memcpy(buf, game_active_session()->archive.decoded, len);
    *pp = buf;
}

/* ---- F_68AA -- resource_load_record_into ------------------------------- */
void resource_load_record_into(dos_uint packed, uint8_t *q)
{
    dos_int n = resource_load_record(packed);
    memcpy(q, game_active_session()->archive.decoded, dos_u16(n));
}
