#include <boot/avb.h>

#include <string.h>

struct avb_vbmeta_header {
    uint8_t magic[4];
    uint32_t required_libavb_version_major;
    uint32_t required_libavb_version_minor;
    uint64_t authentication_data_block_size;
    uint64_t auxiliary_data_block_size;
    uint32_t algorithm_type;
    uint64_t hash_offset;
    uint64_t hash_size;
    uint64_t signature_offset;
    uint64_t signature_size;
    uint64_t public_key_offset;
    uint64_t public_key_size;
    uint64_t public_key_metadata_offset;
    uint64_t public_key_metadata_size;
    uint64_t descriptors_offset;
    uint64_t descriptors_size;
    uint64_t rollback_index;
    uint32_t flags;
    uint32_t rollback_index_location;
    uint8_t release_string[AVB_RELEASE_STRING_SIZE];
    uint8_t reserved[80];
} __attribute__((packed));

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
}

static int block_range(uint64_t total, uint64_t off, uint64_t size)
{
    return off <= total && size <= total - off;
}

static void copy_release(char *dst, const uint8_t *src)
{
    size_t i;
    for (i = 0; i < AVB_RELEASE_STRING_SIZE; i++) {
        dst[i] = (char)src[i];
        if (dst[i] == '\0')
            break;
    }
    dst[AVB_RELEASE_STRING_SIZE] = '\0';
}

int avb_parse(const void *buf, size_t len, struct avb_info *out)
{
    const struct avb_vbmeta_header *h = (const struct avb_vbmeta_header *)buf;
    const uint8_t *p = (const uint8_t *)buf;
    uint64_t auth_size, aux_size, desc_off, desc_size;
    uint64_t aux_start;
    uint64_t pos;
    uint32_t count = 0;

    if (buf == NULL || out == NULL || len < AVB_VBMETA_HEADER_SIZE)
        return -1;
    if (memcmp(p, AVB_MAGIC, AVB_MAGIC_SIZE) != 0)
        return -2;

    memset(out, 0, sizeof(*out));
    out->required_major = le32(p + 4);
    out->required_minor = le32(p + 8);
    auth_size = le64(p + 12);
    aux_size = le64(p + 20);
    out->auth_block_size = auth_size;
    out->aux_block_size = aux_size;
    out->algorithm_type = le32(p + 28);
    out->rollback_index = le64(p + 112);
    out->flags = le32(p + 120);
    out->rollback_index_location = le32(p + 124);
    copy_release(out->release_string, p + 128);

    if (auth_size > 0xffffffffu || aux_size > 0xffffffffu)
        return -3;
    if (auth_size > len - AVB_VBMETA_HEADER_SIZE)
        return -4;
    if (aux_size > len - AVB_VBMETA_HEADER_SIZE - auth_size)
        return -4;

    out->auth_block = p + AVB_VBMETA_HEADER_SIZE;
    out->aux_block = out->auth_block + auth_size;
    out->total_size = AVB_VBMETA_HEADER_SIZE + auth_size + aux_size;

    aux_start = AVB_VBMETA_HEADER_SIZE + auth_size;
    desc_off = le64(p + 96);
    desc_size = le64(p + 104);
    if (!block_range(aux_size, desc_off, desc_size))
        return -5;
    if (desc_size > 0xffffffffu)
        return -5;

    pos = aux_start + desc_off;
    while (pos < aux_start + desc_off + desc_size && count < AVB_MAX_DESCRIPTORS) {
        uint64_t tag, n;
        if (aux_start + desc_off + desc_size - pos < 16)
            return -6;
        tag = le64(p + pos);
        n = le64(p + pos + 8);
        if (n > aux_start + desc_off + desc_size - pos - 16)
            return -7;
        out->descriptors[count].tag = tag;
        out->descriptors[count].num_bytes_following = n;
        out->descriptors[count].payload = p + pos + 16;
        out->descriptors[count].payload_size = n;
        count++;
        pos += 16 + ((n + 7) & ~(uint64_t)7);
    }
    out->descriptor_count = count;
    return 0;
}

int avb_get_kernel_cmdline(const struct avb_info *info, const char **cmdline,
                           uint32_t *length)
{
    uint32_t i;
    if (info == NULL || cmdline == NULL || length == NULL)
        return -1;
    for (i = 0; i < info->descriptor_count; i++) {
        const struct avb_descriptor *d = &info->descriptors[i];
        if (d->tag != AVB_DESC_KERNEL_CMDLINE || d->payload_size < 8)
            continue;
        *length = le32(d->payload + 4);
        if (*length > d->payload_size - 8)
            return -2;
        *cmdline = (const char *)(d->payload + 8);
        return 0;
    }
    return -1;
}

int avb_find_property(const struct avb_info *info, const char *key,
                      const char **value, uint32_t *length)
{
    uint32_t i;
    size_t key_len;
    if (info == NULL || key == NULL || value == NULL || length == NULL)
        return -1;
    key_len = strlen(key);
    for (i = 0; i < info->descriptor_count; i++) {
        const struct avb_descriptor *d = &info->descriptors[i];
        uint64_t klen, vlen;
        if (d->tag != AVB_DESC_PROPERTY || d->payload_size < 16)
            continue;
        klen = le64(d->payload + 0);
        vlen = le64(d->payload + 8);
        if (klen > d->payload_size || vlen > d->payload_size - 16 - klen)
            continue;
        if (klen == key_len &&
            memcmp(d->payload + 16, key, key_len) == 0) {
            *value = (const char *)(d->payload + 16 + klen);
            *length = (uint32_t)vlen;
            return 0;
        }
    }
    return -1;
}

const char *avb_descriptor_name(uint64_t tag)
{
    switch (tag) {
    case AVB_DESC_PROPERTY: return "property";
    case AVB_DESC_HASHTREE: return "hashtree";
    case AVB_DESC_HASH: return "hash";
    case AVB_DESC_KERNEL_CMDLINE: return "kernel_cmdline";
    case AVB_DESC_CHAIN_PARTITION: return "chain_partition";
    default: return "unknown";
    }
}
