/*
 * Header-only parser used by the LK loader when it does not want to read a
 * whole multi-megabyte image before deciding what to do next.
 */
#include <boot/bootimg.h>

#include <string.h>

struct boot_img_hdr_v0_h {
    uint8_t magic[8];
    uint32_t kernel_size, kernel_addr;
    uint32_t ramdisk_size, ramdisk_addr;
    uint32_t second_size, second_addr;
    uint32_t tags_addr, page_size;
    uint32_t header_version, os_version;
    uint8_t name[16];
    uint8_t cmdline[512];
    uint32_t id[8];
    uint8_t extra_cmdline[1024];
} __attribute__((packed));

struct boot_img_hdr_v1_h {
    struct boot_img_hdr_v0_h v0;
    uint32_t recovery_dtbo_size;
    uint64_t recovery_dtbo_offset;
    uint32_t header_size;
} __attribute__((packed));

struct boot_img_hdr_v2_h {
    struct boot_img_hdr_v1_h v1;
    uint32_t dtb_size;
    uint64_t dtb_addr;
} __attribute__((packed));

struct boot_img_hdr_v3_h {
    uint8_t magic[8];
    uint32_t kernel_size;
    uint32_t ramdisk_size;
    uint32_t os_version;
    uint32_t header_size;
    uint32_t reserved[4];
    uint32_t header_version;
    uint8_t cmdline[1536];
} __attribute__((packed));

struct boot_img_hdr_v4_h {
    struct boot_img_hdr_v3_h v3;
    uint32_t signature_size;
} __attribute__((packed));

static uint64_t up(uint64_t v, uint32_t page)
{
    return (v + page - 1) & ~((uint64_t)page - 1);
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

static int comp_ok(const struct bootimg_component *c, uint64_t image_size)
{
    return c->size == 0 ||
           (c->offset <= image_size && c->size <= image_size - c->offset);
}

int bootimg_parse_header(const void *buf, size_t len, uint64_t image_size,
                         struct bootimg_info *out)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t version;

    if (buf == NULL || out == NULL || len < 48)
        return BOOTIMG_ERR_ARG;
    if (memcmp(p, BOOTIMG_MAGIC, 8) != 0)
        return BOOTIMG_ERR_MAGIC;

    memset(out, 0, sizeof(*out));
    memcpy(&version, p + 40, sizeof(version));

    if (version == 3 || version == 4) {
        const struct boot_img_hdr_v3_h *h3 = (const struct boot_img_hdr_v3_h *)p;
        const struct boot_img_hdr_v4_h *h4 = (const struct boot_img_hdr_v4_h *)p;
        uint64_t off;
        if (len < (version == 3 ? 1580u : 1584u))
            return BOOTIMG_ERR_TRUNCATED;
        if (h3->header_size < (version == 3 ? 1580u : 1584u) ||
            h3->header_size > 4096)
            return BOOTIMG_ERR_HEADER_SIZE;
        out->header_version = version;
        out->header_size = h3->header_size;
        out->page_size = 4096;
        out->os_version = h3->os_version;
        copy_cmdline(out->cmdline, sizeof(out->cmdline), h3->cmdline,
                     sizeof(h3->cmdline));
        out->kernel.size = h3->kernel_size;
        out->ramdisk.size = h3->ramdisk_size;
        off = 4096;
        out->kernel.offset = off;
        off = up(off + h3->kernel_size, 4096);
        out->ramdisk.offset = off;
        off = up(off + h3->ramdisk_size, 4096);
        if (version == 4) {
            out->signature_size = h4->signature_size;
            out->signature.offset = off;
            out->signature.size = h4->signature_size;
            if (h3->kernel_size == 0 && h3->ramdisk_size != 0) {
                out->kind = BOOTIMG_KIND_INIT_BOOT;
                out->is_init_boot = 1;
            }
        } else {
            out->kind = BOOTIMG_KIND_BOOT;
        }
        if (out->signature.size > image_size ||
            out->signature.offset > image_size - out->signature.size)
            return BOOTIMG_ERR_COMPONENT;
        if (!comp_ok(&out->kernel, image_size) ||
            !comp_ok(&out->ramdisk, image_size))
            return BOOTIMG_ERR_COMPONENT;
        return BOOTIMG_OK;
    }

    if (version > 2)
        return BOOTIMG_ERR_VERSION;
    {
        const struct boot_img_hdr_v0_h *h0 = (const struct boot_img_hdr_v0_h *)p;
        const struct boot_img_hdr_v1_h *h1 = (const struct boot_img_hdr_v1_h *)p;
        const struct boot_img_hdr_v2_h *h2 = (const struct boot_img_hdr_v2_h *)p;
        uint64_t off;
        uint32_t page = h0->page_size;
        if (page < 2048 || page > (1u << 20) || (page & (page - 1)) != 0)
            return BOOTIMG_ERR_PAGE_SIZE;
        if (len < (version == 0 ? 1632u : version == 1 ? 1648u : 1660u))
            return BOOTIMG_ERR_TRUNCATED;
        out->header_version = version;
        out->page_size = page;
        out->os_version = h0->os_version;
        out->header_size = version == 0 ? 1632u : version == 1 ? 1648u : 1660u;
        out->kind = BOOTIMG_KIND_BOOT;
        copy_cmdline(out->cmdline, sizeof(out->cmdline), h0->cmdline,
                     sizeof(h0->cmdline));
        if (h0->extra_cmdline[0] != '\0' && h0->extra_cmdline[0] != 0xff)
            bootimg_cmdline_append(out->cmdline, sizeof(out->cmdline),
                                   (const char *)h0->extra_cmdline);
        out->kernel.size = h0->kernel_size;
        out->ramdisk.size = h0->ramdisk_size;
        out->second.size = h0->second_size;
        off = page;
        out->kernel.offset = off;
        off = up(off + h0->kernel_size, page);
        out->ramdisk.offset = off;
        off = up(off + h0->ramdisk_size, page);
        out->second.offset = off;
        off = up(off + h0->second_size, page);
        if (version >= 1) {
            out->recovery_dtbo.size = h1->recovery_dtbo_size;
            if (h1->recovery_dtbo_size != 0) {
                out->recovery_dtbo.offset = h1->recovery_dtbo_offset ?
                                            h1->recovery_dtbo_offset : off;
                off = up(out->recovery_dtbo.offset +
                         h1->recovery_dtbo_size, page);
            }
        }
        if (version >= 2) {
            out->dtb.size = h2->dtb_size;
            out->dtb.offset = off;
        }
        if (out->dtb.size > image_size ||
            out->dtb.offset > image_size - out->dtb.size)
            return BOOTIMG_ERR_COMPONENT;
        if (!comp_ok(&out->kernel, image_size) ||
            !comp_ok(&out->ramdisk, image_size) ||
            !comp_ok(&out->second, image_size) ||
            !comp_ok(&out->recovery_dtbo, image_size) ||
            !comp_ok(&out->dtb, image_size))
            return BOOTIMG_ERR_COMPONENT;
        return BOOTIMG_OK;
    }
}
