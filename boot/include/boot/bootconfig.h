#ifndef BOOT_BOOTCONFIG_H
#define BOOT_BOOTCONFIG_H

#include <stddef.h>
#include <stdint.h>

#define BOOTCONFIG_MAX_PARAMS 32
#define BOOTCONFIG_TRAILER_SIZE 20u
#define BOOTCONFIG_MAGIC "#BOOTCONFIG\n"
#define BOOTCONFIG_MAGIC_SIZE 12u

struct bootconfig_param {
    const char *key;
    uint32_t key_len;
    const char *value;
    uint32_t value_len;
};

struct bootconfig_info {
    uint32_t count;
    uint32_t text_size;
    uint32_t checksum;
    int has_trailer;
    struct bootconfig_param params[BOOTCONFIG_MAX_PARAMS];
};

/* Parse bootconfig text.  If has_trailer is non-zero, validate the 20-byte
 * trailer at the end (size, byte-sum checksum, "#BOOTCONFIG\n" magic). */
int bootconfig_parse(const void *buf, size_t len, int has_trailer,
                     struct bootconfig_info *out);

/* Find a key in a parsed config.  Returns NULL if not present. */
const struct bootconfig_param *bootconfig_find(const struct bootconfig_info *info,
                                               const char *key);

/* Byte-sum checksum used by the bootconfig trailer. */
uint32_t bootconfig_checksum(const void *buf, size_t len);

#endif
