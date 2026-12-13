#include <boot/dtbo.h>
#include <boot/dtb.h>

#include <string.h>

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

int dtbo_parse(const void *buf, size_t len, struct dtbo_info *out)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t i;

    if (buf == NULL || out == NULL || len < 32)
        return -1;
    if (be32(p) != DTBO_MAGIC)
        return -2;
    memset(out, 0, sizeof(*out));
    out->total_size = be32(p + 4);
    out->header_size = be32(p + 8);
    out->entry_size = be32(p + 12);
    out->entry_count = be32(p + 16);
    out->entries_offset = be32(p + 20);
    out->image_size = (uint32_t)len;

    if (out->total_size > len || out->total_size < 32)
        return -3;
    if (out->header_size < 32 || out->header_size > out->total_size)
        return -4;
    if (out->entry_size < 40)
        return -5;
    if (out->entry_count > DTBO_MAX_ENTRIES)
        return -6;
    if (out->entries_offset > out->total_size)
        return -7;
    if (out->entry_count != 0 &&
        (uint64_t)out->entry_count * out->entry_size >
        (uint64_t)out->total_size - out->entries_offset)
        return -7;

    for (i = 0; i < out->entry_count; i++) {
        const uint8_t *e = p + out->entries_offset + i * out->entry_size;
        struct dtbo_entry *dst = &out->entries[i];
        uint32_t j;
        dst->dt_size = be32(e + 0);
        dst->dt_offset = be32(e + 4);
        dst->id = be32(e + 8);
        dst->rev = be32(e + 12);
        for (j = 0; j < DTBO_CUSTOM_SIZE; j++)
            dst->custom[j] = be32(e + 16 + j * 4);
        if (dst->dt_offset > out->total_size ||
            dst->dt_size > out->total_size - dst->dt_offset)
            return -8;
        dst->data = p + dst->dt_offset;
        if (dtb_validate(dst->data, dst->dt_size, NULL) != 0)
            return -9;
        out->entries_parsed++;
    }
    return 0;
}

int dtbo_select(const struct dtbo_info *info, uint32_t id, uint32_t rev,
                int exact_rev)
{
    uint32_t i;
    int fallback = -1;
    if (info == NULL)
        return -1;
    for (i = 0; i < info->entries_parsed; i++) {
        if (info->entries[i].id != id)
            continue;
        if (info->entries[i].rev == rev)
            return (int)i;
        if (fallback < 0)
            fallback = (int)i;
    }
    return exact_rev ? -1 : fallback;
}

int dtbo_apply(const struct dtbo_info *info, uint32_t entry_index,
               const void *base, size_t base_len,
               void *out, size_t out_size,
               void *scratch, size_t scratch_size)
{
    if (info == NULL || entry_index >= info->entries_parsed)
        return -1;
    return dtb_apply_overlay(base, base_len,
                             info->entries[entry_index].data,
                             info->entries[entry_index].dt_size,
                             out, out_size, scratch, scratch_size);
}
