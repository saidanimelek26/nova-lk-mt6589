#include <boot/bootimg.h>

#include <string.h>

struct boot_img_hdr_v0 {
    uint8_t magic[BOOTIMG_MAGIC_SIZE];
    uint32_t kernel_size;
    uint32_t kernel_addr;
    uint32_t ramdisk_size;
    uint32_t ramdisk_addr;
    uint32_t second_size;
    uint32_t second_addr;
    uint32_t tags_addr;
    uint32_t page_size;
    uint32_t header_version;
    uint32_t os_version;
    uint8_t name[BOOTIMG_NAME_SIZE];
    uint8_t cmdline[BOOTIMG_ARGS_SIZE];
    uint32_t id[8];
    uint8_t extra_cmdline[BOOTIMG_EXTRA_ARGS_SIZE];
} __attribute__((packed));

struct boot_img_hdr_v1 {
    struct boot_img_hdr_v0 v0;
    uint32_t recovery_dtbo_size;
    uint64_t recovery_dtbo_offset;
    uint32_t header_size;
} __attribute__((packed));

struct boot_img_hdr_v2 {
    struct boot_img_hdr_v1 v1;
    uint32_t dtb_size;
    uint64_t dtb_addr;
} __attribute__((packed));

struct boot_img_hdr_v3 {
    uint8_t magic[BOOTIMG_MAGIC_SIZE];
    uint32_t kernel_size;
    uint32_t ramdisk_size;
    uint32_t os_version;
    uint32_t header_size;
    uint32_t reserved[4];
    uint32_t header_version;
    uint8_t cmdline[BOOTIMG_CMDLINE_SIZE];
} __attribute__((packed));

struct boot_img_hdr_v4 {
    struct boot_img_hdr_v3 v3;
    uint32_t signature_size;
} __attribute__((packed));

struct vendor_boot_img_hdr_v3 {
    uint8_t magic[VENDOR_BOOT_MAGIC_SIZE];
    uint32_t header_version;
    uint32_t page_size;
    uint32_t kernel_addr;
    uint32_t ramdisk_addr;
    uint32_t vendor_ramdisk_size;
    uint8_t cmdline[VENDOR_BOOT_ARGS_SIZE];
    uint32_t tags_addr;
    uint8_t name[VENDOR_BOOT_NAME_SIZE];
    uint32_t header_size;
    uint32_t dtb_size;
    uint64_t dtb_addr;
} __attribute__((packed));

struct vendor_boot_img_hdr_v4 {
    struct vendor_boot_img_hdr_v3 v3;
    uint32_t vendor_ramdisk_table_size;
    uint32_t vendor_ramdisk_table_entry_num;
    uint32_t vendor_ramdisk_table_entry_size;
    uint32_t bootconfig_size;
} __attribute__((packed));

struct vendor_ramdisk_table_entry_v4 {
    uint32_t ramdisk_size;
    uint32_t ramdisk_offset;
    uint32_t ramdisk_type;
    uint8_t ramdisk_name[VENDOR_RAMDISK_NAME_SIZE];
    uint32_t board_id[VENDOR_RAMDISK_BOARD_IDS];
} __attribute__((packed));

static uint64_t align_up(uint64_t value, uint32_t alignment, int *err)
{
    uint64_t mask;
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        *err = BOOTIMG_ERR_PAGE_SIZE;
        return 0;
    }
    mask = (uint64_t)alignment - 1;
    if (value > (((uint64_t)-1) - mask)) {
        *err = BOOTIMG_ERR_OVERFLOW;
        return 0;
    }
    return (value + mask) & ~mask;
}

static int add_component(struct bootimg_component *c, const uint8_t *base,
                         size_t len, uint64_t offset, uint64_t size)
{
    if (size == 0) {
        c->data = NULL;
        c->offset = offset;
        c->size = 0;
        return BOOTIMG_OK;
    }
    if (offset > len || size > (uint64_t)len - offset) {
        return BOOTIMG_ERR_COMPONENT;
    }
    c->data = base + (size_t)offset;
    c->offset = offset;
    c->size = size;
    return BOOTIMG_OK;
}

static void copy_name(char *dst, size_t dst_size, const uint8_t *src)
{
    size_t i;
    if (dst_size == 0)
        return;
    for (i = 0; i + 1 < dst_size && i < BOOTIMG_NAME_SIZE; i++) {
        dst[i] = (char)src[i];
        if (dst[i] == '\0')
            break;
    }
    dst[i] = '\0';
}

static void copy_name_n(char *dst, size_t dst_size, const uint8_t *src,
                        size_t src_size)
{
    size_t i;
    if (dst_size == 0)
        return;
    for (i = 0; i + 1 < dst_size && i < src_size; i++) {
        dst[i] = (char)src[i];
        if (dst[i] == '\0')
            break;
    }
    dst[i] = '\0';
}

static void copy_cmdline(char *dst, size_t dst_size, const uint8_t *src,
                         size_t src_size)
{
    size_t i;
    if (dst_size == 0)
        return;
    for (i = 0; i + 1 < dst_size && i < src_size; i++) {
        dst[i] = (char)src[i];
        if (dst[i] == '\0')
            break;
    }
    dst[i] = '\0';
}

static int valid_page_size(uint32_t page_size)
{
    if (page_size < 2048 || page_size > (1u << 20))
        return 0;
    return (page_size & (page_size - 1)) == 0;
}

static int parse_v0_v2(const void *buf, size_t len, struct bootimg_info *out)
{
    const struct boot_img_hdr_v0 *hdr = (const struct boot_img_hdr_v0 *)buf;
    const struct boot_img_hdr_v1 *h1;
    const struct boot_img_hdr_v2 *h2;
    uint32_t version = hdr->header_version;
    uint32_t expected_header;
    uint64_t off;
    int err = BOOTIMG_OK;

    if (version > 2)
        return BOOTIMG_ERR_VERSION;
    if (len < BOOTIMG_HEADER_V0_SIZE)
        return BOOTIMG_ERR_TRUNCATED;
    if (!valid_page_size(hdr->page_size))
        return BOOTIMG_ERR_PAGE_SIZE;

    expected_header = version == 0 ? BOOTIMG_HEADER_V0_SIZE :
                      version == 1 ? BOOTIMG_HEADER_V1_SIZE :
                                     BOOTIMG_HEADER_V2_SIZE;
    if (len < expected_header)
        return BOOTIMG_ERR_TRUNCATED;

    memset(out, 0, sizeof(*out));
    out->header_version = version;
    out->page_size = hdr->page_size;
    out->os_version = hdr->os_version;
    out->kind = BOOTIMG_KIND_BOOT;
    copy_name(out->name, sizeof(out->name), hdr->name);
    copy_cmdline(out->cmdline, sizeof(out->cmdline), hdr->cmdline,
                 BOOTIMG_ARGS_SIZE);
    if (hdr->extra_cmdline[0] != '\0' && hdr->extra_cmdline[0] != 0xff)
        bootimg_cmdline_append(out->cmdline, sizeof(out->cmdline),
                               (const char *)hdr->extra_cmdline);

    out->header_size = version == 0 ? BOOTIMG_HEADER_V0_SIZE :
                       version == 1 ? BOOTIMG_HEADER_V1_SIZE :
                                      BOOTIMG_HEADER_V2_SIZE;
    if (version >= 1) {
        h1 = (const struct boot_img_hdr_v1 *)buf;
        if (h1->header_size != 0) {
            if (h1->header_size < expected_header ||
                h1->header_size > hdr->page_size)
                return BOOTIMG_ERR_HEADER_SIZE;
            out->header_size = h1->header_size;
        }
        out->recovery_dtbo.size = h1->recovery_dtbo_size;
    }
    if (version >= 2) {
        h2 = (const struct boot_img_hdr_v2 *)buf;
        out->dtb.size = h2->dtb_size;
    }

    off = hdr->page_size;
    err = add_component(&out->kernel, buf, len, off, hdr->kernel_size);
    if (err) return err;
    off = align_up(off + hdr->kernel_size, hdr->page_size, &err);
    if (err) return err;
    err = add_component(&out->ramdisk, buf, len, off, hdr->ramdisk_size);
    if (err) return err;
    off = align_up(off + hdr->ramdisk_size, hdr->page_size, &err);
    if (err) return err;
    err = add_component(&out->second, buf, len, off, hdr->second_size);
    if (err) return err;
    off = align_up(off + hdr->second_size, hdr->page_size, &err);
    if (err) return err;

    if (version >= 1) {
        h1 = (const struct boot_img_hdr_v1 *)buf;
        if (h1->recovery_dtbo_size != 0) {
            uint64_t rec_off = h1->recovery_dtbo_offset;
            if (rec_off == 0)
                rec_off = off;
            err = add_component(&out->recovery_dtbo, buf, len, rec_off,
                                h1->recovery_dtbo_size);
            if (err) return err;
            off = align_up(rec_off + h1->recovery_dtbo_size,
                           hdr->page_size, &err);
            if (err) return err;
        }
    }
    if (version >= 2) {
        h2 = (const struct boot_img_hdr_v2 *)buf;
        err = add_component(&out->dtb, buf, len, off, h2->dtb_size);
        if (err) return err;
    }
    return BOOTIMG_OK;
}

static int parse_v3_v4(const void *buf, size_t len, struct bootimg_info *out)
{
    const struct boot_img_hdr_v3 *h3 = (const struct boot_img_hdr_v3 *)buf;
    const struct boot_img_hdr_v4 *h4 = (const struct boot_img_hdr_v4 *)buf;
    uint32_t version = h3->header_version;
    uint32_t expected_header = version == 3 ? BOOTIMG_HEADER_V3_SIZE :
                                             BOOTIMG_HEADER_V4_SIZE;
    uint64_t off = 4096;
    int err = BOOTIMG_OK;

    if (len < expected_header)
        return BOOTIMG_ERR_TRUNCATED;
    if (h3->header_size < expected_header || h3->header_size > 4096)
        return BOOTIMG_ERR_HEADER_SIZE;

    memset(out, 0, sizeof(*out));
    out->header_version = version;
    out->header_size = h3->header_size;
    out->page_size = 4096;
    out->os_version = h3->os_version;
    out->kind = BOOTIMG_KIND_BOOT;
    copy_cmdline(out->cmdline, sizeof(out->cmdline), h3->cmdline,
                 BOOTIMG_CMDLINE_SIZE);
    if (version == 4)
        out->signature_size = h4->signature_size;

    err = add_component(&out->kernel, buf, len, off, h3->kernel_size);
    if (err) return err;
    off = align_up(off + h3->kernel_size, 4096, &err);
    if (err) return err;
    err = add_component(&out->ramdisk, buf, len, off, h3->ramdisk_size);
    if (err) return err;
    off = align_up(off + h3->ramdisk_size, 4096, &err);
    if (err) return err;

    if (version == 4) {
        err = add_component(&out->signature, buf, len, off,
                            h4->signature_size);
        if (err) return err;
        if (h3->kernel_size == 0 && h3->ramdisk_size != 0) {
            out->kind = BOOTIMG_KIND_INIT_BOOT;
            out->is_init_boot = 1;
        }
    }
    return BOOTIMG_OK;
}

int bootimg_parse(const void *buf, size_t len, struct bootimg_info *out)
{
    if (buf == NULL || out == NULL)
        return BOOTIMG_ERR_ARG;
    if (len < BOOTIMG_MAGIC_SIZE)
        return BOOTIMG_ERR_TRUNCATED;
    if (memcmp(buf, BOOTIMG_MAGIC, BOOTIMG_MAGIC_SIZE) != 0)
        return BOOTIMG_ERR_MAGIC;

    if (len >= BOOTIMG_HEADER_V3_SIZE) {
        const struct boot_img_hdr_v3 *h3 = (const struct boot_img_hdr_v3 *)buf;
        if (h3->header_version == 3 || h3->header_version == 4) {
            int err = parse_v3_v4(buf, len, out);
            if (err == BOOTIMG_OK && h3->header_version == 3)
                out->kind = BOOTIMG_KIND_BOOT;
            return err;
        }
    }
    return parse_v0_v2(buf, len, out);
}

int vendor_boot_parse(const void *buf, size_t len, struct vendor_boot_info *out)
{
    const struct vendor_boot_img_hdr_v3 *h3 =
        (const struct vendor_boot_img_hdr_v3 *)buf;
    const struct vendor_boot_img_hdr_v4 *h4 =
        (const struct vendor_boot_img_hdr_v4 *)buf;
    uint32_t version;
    uint32_t expected_header;
    uint64_t off;
    uint32_t i;
    int err = BOOTIMG_OK;

    if (buf == NULL || out == NULL)
        return BOOTIMG_ERR_ARG;
    if (len < VENDOR_BOOT_MAGIC_SIZE)
        return BOOTIMG_ERR_TRUNCATED;
    if (memcmp(buf, VENDOR_BOOT_MAGIC, VENDOR_BOOT_MAGIC_SIZE) != 0)
        return BOOTIMG_ERR_MAGIC;
    if (len < 16)
        return BOOTIMG_ERR_TRUNCATED;
    version = h3->header_version;
    if (version != 3 && version != 4)
        return BOOTIMG_ERR_VERSION;
    expected_header = version == 3 ? VENDOR_BOOT_HEADER_V3_SIZE :
                                     VENDOR_BOOT_HEADER_V4_SIZE;
    if (len < expected_header)
        return BOOTIMG_ERR_TRUNCATED;
    if (!valid_page_size(h3->page_size))
        return BOOTIMG_ERR_PAGE_SIZE;
    if (h3->header_size < expected_header || h3->header_size > h3->page_size)
        return BOOTIMG_ERR_HEADER_SIZE;

    memset(out, 0, sizeof(*out));
    out->header_version = version;
    out->header_size = h3->header_size;
    out->page_size = h3->page_size;
    out->kernel_addr = h3->kernel_addr;
    out->ramdisk_addr = h3->ramdisk_addr;
    out->tags_addr = h3->tags_addr;
    copy_name(out->name, sizeof(out->name), h3->name);
    copy_cmdline(out->cmdline, sizeof(out->cmdline), h3->cmdline,
                 VENDOR_BOOT_ARGS_SIZE);

    off = h3->page_size;
    err = add_component(&out->vendor_ramdisk, buf, len, off,
                        h3->vendor_ramdisk_size);
    if (err) return err;
    off = align_up(off + h3->vendor_ramdisk_size, h3->page_size, &err);
    if (err) return err;
    err = add_component(&out->dtb, buf, len, off, h3->dtb_size);
    if (err) return err;
    off = align_up(off + h3->dtb_size, h3->page_size, &err);
    if (err) return err;

    if (version == 4) {
        uint64_t table_end;
        if (h4->vendor_ramdisk_table_entry_num > BOOTIMG_MAX_VENDOR_RAMDISKS)
            return BOOTIMG_ERR_TABLE;
        if (h4->vendor_ramdisk_table_entry_size <
            VENDOR_RAMDISK_ENTRY_V4_SIZE)
            return BOOTIMG_ERR_TABLE;
        if (h4->vendor_ramdisk_table_entry_num != 0 &&
            h4->vendor_ramdisk_table_size <
            h4->vendor_ramdisk_table_entry_num *
            h4->vendor_ramdisk_table_entry_size)
            return BOOTIMG_ERR_TABLE;
        err = add_component(&out->ramdisk_table, buf, len, off,
                            h4->vendor_ramdisk_table_size);
        if (err) return err;
        table_end = off + h4->vendor_ramdisk_table_size;
        off = align_up(table_end, h3->page_size, &err);
        if (err) return err;
        err = add_component(&out->bootconfig, buf, len, off,
                            h4->bootconfig_size);
        if (err) return err;
        out->table_entry_num = h4->vendor_ramdisk_table_entry_num;
        out->table_entry_size = h4->vendor_ramdisk_table_entry_size;
        for (i = 0; i < h4->vendor_ramdisk_table_entry_num; i++) {
            const struct vendor_ramdisk_table_entry_v4 *e =
                (const struct vendor_ramdisk_table_entry_v4 *)
                (out->ramdisk_table.data + i * h4->vendor_ramdisk_table_entry_size);
            struct vendor_ramdisk_entry *dst = &out->entries[i];
            uint32_t j;
            dst->size = e->ramdisk_size;
            dst->offset = e->ramdisk_offset;
            dst->type = e->ramdisk_type;
            copy_name_n(dst->name, sizeof(dst->name), e->ramdisk_name,
                        VENDOR_RAMDISK_NAME_SIZE);
            for (j = 0; j < VENDOR_RAMDISK_BOARD_IDS; j++)
                dst->board_id[j] = e->board_id[j];
            if (dst->size != 0 &&
                (dst->offset > h3->vendor_ramdisk_size ||
                 dst->size > h3->vendor_ramdisk_size - dst->offset))
                return BOOTIMG_ERR_TABLE;
            out->entries_parsed++;
        }
    }
    return BOOTIMG_OK;
}

static uint32_t rd32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int bootimg_probe_kernel(const void *buf, size_t len, int *arch, int *comp)
{
    const uint8_t *p = (const uint8_t *)buf;
    int a = BOOTIMG_ARCH_UNKNOWN;
    int c = BOOTIMG_COMP_NONE;

    if (buf == NULL || len < 4)
        return BOOTIMG_ERR_ARG;
    if (len >= 0x3c && memcmp(p + 0x38, "ARM\x64", 4) == 0)
        a = BOOTIMG_ARCH_ARM64_IMAGE;
    else if (len >= 0x28 && rd32le(p + 0x24) == 0x016f2818u)
        a = BOOTIMG_ARCH_ARM32_ZIMAGE;

    if (p[0] == 0x1f && p[1] == 0x8b)
        c = BOOTIMG_COMP_GZIP;
    else if (len >= 6 && p[0] == 0xfd && p[1] == 0x37 &&
             p[2] == 0x7a && p[3] == 0x58 && p[4] == 0x5a && p[5] == 0x00)
        c = BOOTIMG_COMP_XZ;
    else if (len >= 4 && p[0] == 0x04 && p[1] == 0x22 &&
             p[2] == 0x4d && p[3] == 0x18)
        c = BOOTIMG_COMP_LZ4;
    else if (len >= 3 && p[0] == 0x42 && p[1] == 0x5a && p[2] == 0x68)
        c = BOOTIMG_COMP_BZIP2;
    else if (len >= 3 && p[0] == 0x5d && p[1] == 0x00 && p[2] == 0x00)
        c = BOOTIMG_COMP_LZMA;

    if (arch) *arch = a;
    if (comp) *comp = c;
    return BOOTIMG_OK;
}

const char *bootimg_arch_name(int arch)
{
    switch (arch) {
    case BOOTIMG_ARCH_ARM32_ZIMAGE: return "ARM32 zImage";
    case BOOTIMG_ARCH_ARM64_IMAGE: return "ARM64 Image";
    default: return "unknown";
    }
}

const char *bootimg_comp_name(int comp)
{
    switch (comp) {
    case BOOTIMG_COMP_GZIP: return "gzip";
    case BOOTIMG_COMP_XZ: return "xz";
    case BOOTIMG_COMP_LZ4: return "lz4";
    case BOOTIMG_COMP_BZIP2: return "bzip2";
    case BOOTIMG_COMP_LZMA: return "lzma";
    default: return "none";
    }
}

int bootimg_mtk_unwrap(const void *buf, size_t len,
                       const uint8_t **payload, size_t *payload_len)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t magic, size;
    if (buf == NULL || len < 8)
        return 1;
    magic = rd32le(p);
    if (magic != 0x58881688u)
        return 1;
    size = rd32le(p + 4);
    if (len < 0x200 || size > len - 0x200)
        return BOOTIMG_ERR_COMPONENT;
    if (payload)
        *payload = p + 0x200;
    if (payload_len)
        *payload_len = size;
    return 0;
}

const char *bootimg_error_string(int err)
{
    switch (err) {
    case BOOTIMG_OK: return "ok";
    case BOOTIMG_ERR_ARG: return "invalid argument";
    case BOOTIMG_ERR_MAGIC: return "bad image magic";
    case BOOTIMG_ERR_VERSION: return "unsupported header version";
    case BOOTIMG_ERR_HEADER_SIZE: return "invalid header size";
    case BOOTIMG_ERR_PAGE_SIZE: return "invalid page size";
    case BOOTIMG_ERR_TRUNCATED: return "image truncated";
    case BOOTIMG_ERR_OVERFLOW: return "offset overflow";
    case BOOTIMG_ERR_COMPONENT: return "component outside image";
    case BOOTIMG_ERR_CMDLINE: return "invalid command line";
    case BOOTIMG_ERR_TABLE: return "invalid vendor ramdisk table";
    case BOOTIMG_ERR_ALIGNMENT: return "invalid alignment";
    default: return "unknown error";
    }
}

int bootimg_cmdline_append(char *dst, size_t dst_size, const char *src)
{
    size_t dlen, slen;
    if (dst == NULL || src == NULL || dst_size == 0)
        return BOOTIMG_ERR_ARG;
    dlen = strlen(dst);
    slen = strlen(src);
    if (dlen >= dst_size)
        return BOOTIMG_ERR_CMDLINE;
    if (dlen != 0 && dst[dlen - 1] != ' ') {
        if (dlen + 1 >= dst_size)
            return BOOTIMG_ERR_CMDLINE;
        dst[dlen++] = ' ';
        dst[dlen] = '\0';
    }
    if (slen >= dst_size - dlen)
        return BOOTIMG_ERR_CMDLINE;
    memcpy(dst + dlen, src, slen + 1);
    return BOOTIMG_OK;
}
