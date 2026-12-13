#ifndef BOOT_GPT_H
#define BOOT_GPT_H

#include <stddef.h>
#include <stdint.h>

#define GPT_MAX_ENTRIES 64
#define GPT_NAME_CHARS 36

struct gpt_entry {
    uint8_t type_guid[16];
    uint8_t unique_guid[16];
    uint64_t first_lba;
    uint64_t last_lba;
    uint64_t attributes;
    char name[GPT_NAME_CHARS + 1];
};

struct gpt_info {
    uint32_t revision;
    uint32_t header_size;
    uint64_t current_lba;
    uint64_t backup_lba;
    uint64_t first_usable_lba;
    uint64_t last_usable_lba;
    uint64_t entries_lba;
    uint32_t entry_count;
    uint32_t entry_size;
    uint32_t entries_parsed;
    struct gpt_entry entries[GPT_MAX_ENTRIES];
};

/* header points to the 92-byte GPT header ("EFI PART"); entries points to the
 * partition entry array. */
int gpt_parse(const void *header, size_t header_len,
              const void *entries, size_t entries_len,
              struct gpt_info *out);

int gpt_find(const struct gpt_info *info, const char *name);

/* Return 1 if the entry name carries an A/B slot suffix. */
int gpt_entry_slot(const struct gpt_entry *entry, char *slot);

/* Return 1 if the partition set contains _a/_b pairs. */
int gpt_has_ab_slots(const struct gpt_info *info);

uint32_t gpt_crc32(const void *buf, size_t len);

#endif
