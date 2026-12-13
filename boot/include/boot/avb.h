#ifndef BOOT_AVB_H
#define BOOT_AVB_H

#include <stddef.h>
#include <stdint.h>

#define AVB_MAGIC "AVB0"
#define AVB_MAGIC_SIZE 4
#define AVB_VBMETA_HEADER_SIZE 256u
#define AVB_RELEASE_STRING_SIZE 48
#define AVB_MAX_DESCRIPTORS 64

enum avb_descriptor_tag {
    AVB_DESC_PROPERTY = 0,
    AVB_DESC_HASHTREE = 1,
    AVB_DESC_HASH = 2,
    AVB_DESC_KERNEL_CMDLINE = 3,
    AVB_DESC_CHAIN_PARTITION = 4,
};

struct avb_descriptor {
    uint64_t tag;
    uint64_t num_bytes_following;
    const uint8_t *payload;
    uint64_t payload_size;
};

struct avb_info {
    uint32_t required_major;
    uint32_t required_minor;
    uint64_t auth_block_size;
    uint64_t aux_block_size;
    uint32_t algorithm_type;
    uint64_t rollback_index;
    uint32_t flags;
    uint32_t rollback_index_location;
    char release_string[AVB_RELEASE_STRING_SIZE + 1];

    const uint8_t *auth_block;
    const uint8_t *aux_block;
    uint64_t total_size;

    uint32_t descriptor_count;
    struct avb_descriptor descriptors[AVB_MAX_DESCRIPTORS];
};

/* Parse a vbmeta image header and descriptor block.  This performs structural
 * validation only; it does not verify hashes or signatures. */
int avb_parse(const void *buf, size_t len, struct avb_info *out);

/* Get the kernel command line descriptor, if present. */
int avb_get_kernel_cmdline(const struct avb_info *info, const char **cmdline,
                           uint32_t *length);

/* Find a property descriptor value.  Returns 0 and sets value/length, or -1. */
int avb_find_property(const struct avb_info *info, const char *key,
                      const char **value, uint32_t *length);

const char *avb_descriptor_name(uint64_t tag);

#endif
