#ifndef BOOT_DTBO_H
#define BOOT_DTBO_H

#include <stddef.h>
#include <stdint.h>

#define DTBO_MAGIC 0xd7b7ab1eu
#define DTBO_MAX_ENTRIES 16
#define DTBO_CUSTOM_SIZE 4

struct dtbo_entry {
    uint32_t dt_size;
    uint32_t dt_offset;
    uint32_t id;
    uint32_t rev;
    uint32_t custom[DTBO_CUSTOM_SIZE];
    const uint8_t *data;
};

struct dtbo_info {
    uint32_t total_size;
    uint32_t header_size;
    uint32_t entry_size;
    uint32_t entry_count;
    uint32_t entries_offset;
    struct dtbo_entry entries[DTBO_MAX_ENTRIES];
    uint32_t entries_parsed;
    uint32_t image_size;
};

/* Parse a DTBO image (mkdtimg table + FDT overlays). */
int dtbo_parse(const void *buf, size_t len, struct dtbo_info *out);

/* Select an entry by id/revision.  Returns index or -1.  If exact_rev is zero,
 * any revision for the id is accepted. */
int dtbo_select(const struct dtbo_info *info, uint32_t id, uint32_t rev,
                int exact_rev);

/* Apply a selected overlay entry to a base DTB. */
int dtbo_apply(const struct dtbo_info *info, uint32_t entry_index,
               const void *base, size_t base_len,
               void *out, size_t out_size,
               void *scratch, size_t scratch_size);

#endif
