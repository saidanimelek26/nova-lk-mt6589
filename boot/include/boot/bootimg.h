/*
 * Modern Android boot image parser.
 *
 * Hardware-independent, allocation-free parser for:
 *   - Android boot image header v0, v1, v2, v3, v4
 *   - vendor_boot header v3, v4 (including vendor ramdisk table)
 *   - init_boot (boot header v4 with kernel_size == 0)
 *
 * The parser only inspects caller-provided buffers.  It does not read flash,
 * allocate memory, decompress anything, or jump to a kernel.  Those actions
 * belong to the platform loader.
 */
#ifndef BOOT_BOOTIMG_H
#define BOOT_BOOTIMG_H

#include <stddef.h>
#include <stdint.h>

#define BOOTIMG_MAGIC              "ANDROID!"
#define BOOTIMG_MAGIC_SIZE         8
#define BOOTIMG_NAME_SIZE          16
#define BOOTIMG_ARGS_SIZE          512
#define BOOTIMG_EXTRA_ARGS_SIZE    1024
#define BOOTIMG_CMDLINE_SIZE       (BOOTIMG_ARGS_SIZE + BOOTIMG_EXTRA_ARGS_SIZE)

#define VENDOR_BOOT_MAGIC          "VNDRBOOT"
#define VENDOR_BOOT_MAGIC_SIZE     8
#define VENDOR_BOOT_ARGS_SIZE      2048
#define VENDOR_BOOT_NAME_SIZE      16
#define VENDOR_RAMDISK_NAME_SIZE   32
#define VENDOR_RAMDISK_BOARD_IDS   16

#define BOOTIMG_HEADER_V0_SIZE     1632u
#define BOOTIMG_HEADER_V1_SIZE     1648u
#define BOOTIMG_HEADER_V2_SIZE     1660u
#define BOOTIMG_HEADER_V3_SIZE     1580u
#define BOOTIMG_HEADER_V4_SIZE     1584u
#define VENDOR_BOOT_HEADER_V3_SIZE 2112u
#define VENDOR_BOOT_HEADER_V4_SIZE 2128u
#define VENDOR_RAMDISK_ENTRY_V4_SIZE 108u

#define BOOTIMG_MAX_VENDOR_RAMDISKS 16

/* Error codes.  All are negative so a caller can use 0 as success. */
enum {
    BOOTIMG_OK = 0,
    BOOTIMG_ERR_ARG = -1,
    BOOTIMG_ERR_MAGIC = -2,
    BOOTIMG_ERR_VERSION = -3,
    BOOTIMG_ERR_HEADER_SIZE = -4,
    BOOTIMG_ERR_PAGE_SIZE = -5,
    BOOTIMG_ERR_TRUNCATED = -6,
    BOOTIMG_ERR_OVERFLOW = -7,
    BOOTIMG_ERR_COMPONENT = -8,
    BOOTIMG_ERR_CMDLINE = -9,
    BOOTIMG_ERR_TABLE = -10,
    BOOTIMG_ERR_ALIGNMENT = -11,
};

enum bootimg_kind {
    BOOTIMG_KIND_UNKNOWN = 0,
    BOOTIMG_KIND_BOOT,
    BOOTIMG_KIND_INIT_BOOT,
    BOOTIMG_KIND_RECOVERY,
    BOOTIMG_KIND_VENDOR_BOOT,
};

struct bootimg_component {
    const uint8_t *data;
    uint64_t offset;
    uint64_t size;
};

struct bootimg_info {
    uint32_t header_version;
    uint32_t header_size;
    uint32_t page_size;
    uint32_t os_version;
    uint32_t signature_size;
    enum bootimg_kind kind;
    int is_init_boot;

    char name[BOOTIMG_NAME_SIZE + 1];
    char cmdline[BOOTIMG_CMDLINE_SIZE + 1];

    struct bootimg_component kernel;
    struct bootimg_component ramdisk;
    struct bootimg_component second;
    struct bootimg_component recovery_dtbo;
    struct bootimg_component dtb;
    struct bootimg_component signature;
};

struct vendor_ramdisk_entry {
    uint32_t size;
    uint32_t offset;
    uint32_t type;
    char name[VENDOR_RAMDISK_NAME_SIZE + 1];
    uint32_t board_id[VENDOR_RAMDISK_BOARD_IDS];
};

struct vendor_boot_info {
    uint32_t header_version;
    uint32_t header_size;
    uint32_t page_size;
    char name[VENDOR_BOOT_NAME_SIZE + 1];
    char cmdline[VENDOR_BOOT_ARGS_SIZE + 1];

    uint32_t kernel_addr;
    uint32_t ramdisk_addr;
    uint32_t tags_addr;

    struct bootimg_component vendor_ramdisk;
    struct bootimg_component dtb;
    struct bootimg_component ramdisk_table;
    struct bootimg_component bootconfig;

    uint32_t table_entry_num;
    uint32_t table_entry_size;
    struct vendor_ramdisk_entry entries[BOOTIMG_MAX_VENDOR_RAMDISKS];
    uint32_t entries_parsed;
};

/* Parse a boot/init_boot/recovery image. */
int bootimg_parse(const void *buf, size_t len, struct bootimg_info *out);

/* Parse only the header, using image_size for component bounds.  Component
 * data pointers are left NULL; offsets and sizes are filled in. */
int bootimg_parse_header(const void *buf, size_t len, uint64_t image_size,
                         struct bootimg_info *out);

/* Parse a vendor_boot image. */
int vendor_boot_parse(const void *buf, size_t len, struct vendor_boot_info *out);

/* Return a human-readable error string. */
const char *bootimg_error_string(int err);

/* Kernel payload probing (does not decompress anything). */
enum bootimg_kernel_arch {
    BOOTIMG_ARCH_UNKNOWN = 0,
    BOOTIMG_ARCH_ARM32_ZIMAGE,
    BOOTIMG_ARCH_ARM64_IMAGE,
};

enum bootimg_kernel_comp {
    BOOTIMG_COMP_NONE = 0,
    BOOTIMG_COMP_GZIP,
    BOOTIMG_COMP_XZ,
    BOOTIMG_COMP_LZ4,
    BOOTIMG_COMP_BZIP2,
    BOOTIMG_COMP_LZMA,
};

int bootimg_probe_kernel(const void *buf, size_t len, int *arch, int *comp);
const char *bootimg_arch_name(int arch);
const char *bootimg_comp_name(int comp);

/* MediaTek wraps kernel/ramdisk in a 0x200-byte MKIMG header (magic
 * 0x58881688, name KERNEL/ROOTFS).  Returns 0 and the payload after it,
 * 1 when no MTK header is present, negative on a malformed header. */
int bootimg_mtk_unwrap(const void *buf, size_t len,
                       const uint8_t **payload, size_t *payload_len);

/* Append a command line fragment, keeping the result NUL terminated. */
int bootimg_cmdline_append(char *dst, size_t dst_size, const char *src);

#endif /* BOOT_BOOTIMG_H */
