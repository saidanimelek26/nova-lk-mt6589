#include <boot/gpt.h>

#include <string.h>

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
}

uint32_t gpt_crc32(const void *buf, size_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t crc = 0xffffffffu;
    size_t i;
    int bit;
    for (i = 0; i < len; i++) {
        crc ^= p[i];
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
    }
    return ~crc;
}

static void utf16le_to_ascii(char *dst, size_t dst_size, const uint8_t *src,
                             size_t src_bytes)
{
    size_t i, o = 0;
    for (i = 0; i + 1 < src_bytes && o < dst_size - 1; i += 2) {
        uint16_t c = (uint16_t)src[i] | ((uint16_t)src[i + 1] << 8);
        if (c == 0)
            break;
        dst[o++] = c < 0x80 ? (char)c : '?';
    }
    dst[o] = '\0';
}

int gpt_parse(const void *header, size_t header_len,
              const void *entries, size_t entries_len,
              struct gpt_info *out)
{
    const uint8_t *h = (const uint8_t *)header;
    const uint8_t *e = (const uint8_t *)entries;
    uint32_t hdr_size, hdr_crc, entry_count, entry_size, entry_crc;
    uint8_t *tmp;
    uint32_t i;
    uint64_t total;

    if (header == NULL || entries == NULL || out == NULL ||
        header_len < 92 || entries_len < 128)
        return -1;
    if (memcmp(h, "EFI PART", 8) != 0)
        return -2;
    hdr_size = le32(h + 12);
    if (hdr_size < 92 || hdr_size > header_len)
        return -3;
    hdr_crc = le32(h + 16);
    tmp = (uint8_t *)header;
    if (hdr_crc != 0) {
        /* The caller's buffer is const; compute CRC with the field zeroed
         * without modifying it. */
        uint32_t crc = 0xffffffffu;
        size_t j;
        int bit;
        for (j = 0; j < hdr_size; j++) {
            uint8_t b = (j >= 16 && j < 20) ? 0 : tmp[j];
            crc ^= b;
            for (bit = 0; bit < 8; bit++)
                crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
        }
        if (~crc != hdr_crc)
            return -4;
    }

    entry_count = le32(h + 80);
    entry_size = le32(h + 84);
    entry_crc = le32(h + 88);
    if (entry_count == 0 || entry_count > GPT_MAX_ENTRIES)
        return -5;
    if (entry_size < 128 || entry_size > 512)
        return -6;
    total = (uint64_t)entry_count * entry_size;
    if (total > entries_len)
        return -7;
    if (entry_crc != 0 && gpt_crc32(entries, (size_t)total) != entry_crc)
        return -8;

    memset(out, 0, sizeof(*out));
    out->revision = le32(h + 8);
    out->header_size = hdr_size;
    out->current_lba = le64(h + 24);
    out->backup_lba = le64(h + 32);
    out->first_usable_lba = le64(h + 40);
    out->last_usable_lba = le64(h + 48);
    out->entries_lba = le64(h + 72);
    out->entry_count = entry_count;
    out->entry_size = entry_size;

    for (i = 0; i < entry_count; i++) {
        const uint8_t *p = e + i * entry_size;
        struct gpt_entry *g = &out->entries[i];
        memcpy(g->type_guid, p, 16);
        memcpy(g->unique_guid, p + 16, 16);
        g->first_lba = le64(p + 32);
        g->last_lba = le64(p + 40);
        g->attributes = le64(p + 48);
        utf16le_to_ascii(g->name, sizeof(g->name), p + 56, 72);
        out->entries_parsed++;
    }
    return 0;
}

int gpt_find(const struct gpt_info *info, const char *name)
{
    uint32_t i;
    if (info == NULL || name == NULL)
        return -1;
    for (i = 0; i < info->entries_parsed; i++) {
        if (strcmp(info->entries[i].name, name) == 0)
            return (int)i;
    }
    return -1;
}

int gpt_entry_slot(const struct gpt_entry *entry, char *slot)
{
    size_t len;
    if (entry == NULL)
        return 0;
    len = strlen(entry->name);
    if (len < 2)
        return 0;
    if (entry->name[len - 2] == '_' &&
        (entry->name[len - 1] == 'a' || entry->name[len - 1] == 'b')) {
        if (slot)
            *slot = entry->name[len - 1];
        return 1;
    }
    if (entry->name[len - 2] == '-' &&
        (entry->name[len - 1] == 'a' || entry->name[len - 1] == 'b')) {
        if (slot)
            *slot = entry->name[len - 1];
        return 1;
    }
    return 0;
}

int gpt_has_ab_slots(const struct gpt_info *info)
{
    int any_a = 0, any_b = 0;
    uint32_t i;
    if (info == NULL)
        return 0;
    for (i = 0; i < info->entries_parsed; i++) {
        char slot;
        if (gpt_entry_slot(&info->entries[i], &slot)) {
            if (slot == 'a')
                any_a = 1;
            else if (slot == 'b')
                any_b = 1;
        }
    }
    return any_a && any_b;
}
