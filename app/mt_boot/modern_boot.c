#include "modern_boot.h"

#include <boot/avb.h>
#include <boot/bootconfig.h>
#include <boot/bootimg.h>
#include <boot/dtb.h>
#include <boot/dtbo.h>
#include <boot/gpt.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <platform/mt_reg_base.h>
#include <platform/boot_mode.h>
#include <mt_partition.h>

#ifdef MODERN_BOOT_SUPPORT
extern void boot_linux(void *kernel, unsigned *tags, char *cmdline,
                       unsigned machtype, void *ramdisk,
                       unsigned ramdisk_size);
extern unsigned board_machtype(void);
extern char g_CMDLINE[];
extern int g_boot_dtb;
extern BOOL DISP_IsLcmFound(void);
extern const char *mt_disp_get_lcm_id(void);
extern UINT32 mt_disp_get_lcd_time(void);
extern UINT32 mt_disp_get_lcd_type(void);
extern BOOTMODE g_boot_mode;
extern void custom_port_in_kernel(BOOTMODE boot_mode, char *command);
#endif


static int is_printable_cmdline(const char *s, size_t n)
{
    size_t i;
    for (i = 0; i < n && s[i] != '\0'; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == 0x7f)
            return 0;
    }
    return 1;
}

static void print_boot_info(const struct bootimg_info *b, const char *label)
{
    printf("[modern-boot] %s: Android boot image v%u\n", label,
           b->header_version);
    printf("[modern-boot]   page=%u header=%u kind=%s\n", b->page_size,
           b->header_size,
           b->kind == BOOTIMG_KIND_INIT_BOOT ? "init_boot" :
           b->kind == BOOTIMG_KIND_RECOVERY ? "recovery" : "boot");
    printf("[modern-boot]   kernel  off=0x%llx size=%u\n",
           (unsigned long long)b->kernel.offset, (unsigned)b->kernel.size);
    printf("[modern-boot]   ramdisk off=0x%llx size=%u\n",
           (unsigned long long)b->ramdisk.offset, (unsigned)b->ramdisk.size);
    if (b->second.size)
        printf("[modern-boot]   second  off=0x%llx size=%u\n",
               (unsigned long long)b->second.offset, (unsigned)b->second.size);
    if (b->recovery_dtbo.size)
        printf("[modern-boot]   rec_dtbo off=0x%llx size=%u\n",
               (unsigned long long)b->recovery_dtbo.offset,
               (unsigned)b->recovery_dtbo.size);
    if (b->dtb.size)
        printf("[modern-boot]   dtb     off=0x%llx size=%u\n",
               (unsigned long long)b->dtb.offset, (unsigned)b->dtb.size);
    if (b->signature.size)
        printf("[modern-boot]   signature off=0x%llx size=%u\n",
               (unsigned long long)b->signature.offset,
               (unsigned)b->signature.size);
    if (b->cmdline[0])
        printf("[modern-boot]   cmdline: %s\n", b->cmdline);
}

static void print_vendor_info(const struct vendor_boot_info *v,
                              const char *label)
{
    uint32_t i;
    printf("[modern-boot] %s: vendor_boot v%u page=%u header=%u\n",
           label, v->header_version, v->page_size, v->header_size);
    printf("[modern-boot]   vendor_ramdisk off=0x%llx size=%u\n",
           (unsigned long long)v->vendor_ramdisk.offset,
           (unsigned)v->vendor_ramdisk.size);
    printf("[modern-boot]   dtb off=0x%llx size=%u\n",
           (unsigned long long)v->dtb.offset, (unsigned)v->dtb.size);
    if (v->ramdisk_table.size)
        printf("[modern-boot]   ramdisk_table off=0x%llx size=%u entries=%u\n",
               (unsigned long long)v->ramdisk_table.offset,
               (unsigned)v->ramdisk_table.size, v->table_entry_num);
    if (v->bootconfig.size)
        printf("[modern-boot]   bootconfig off=0x%llx size=%u\n",
               (unsigned long long)v->bootconfig.offset,
               (unsigned)v->bootconfig.size);
    for (i = 0; i < v->entries_parsed; i++) {
        const struct vendor_ramdisk_entry *e = &v->entries[i];
        printf("[modern-boot]   ramdisk[%u] name=%s type=%u off=%u size=%u\n",
               i, e->name, e->type, e->offset, e->size);
    }
    if (v->cmdline[0])
        printf("[modern-boot]   cmdline: %s\n", v->cmdline);
}

int modern_boot_inspect(const void *buf, size_t len, const char *label)
{
    if (buf == NULL || len < 8)
        return -1;

    if (memcmp(buf, BOOTIMG_MAGIC, 8) == 0) {
        struct bootimg_info b;
        int ret = bootimg_parse(buf, len, &b);
        if (ret != 0)
            ret = bootimg_parse_header(buf, len, len, &b);
        if (ret != 0) {
            printf("[modern-boot] invalid Android boot image: %s\n",
                   bootimg_error_string(ret));
            return -1;
        }
        print_boot_info(&b, label ? label : "image");
        if (b.kernel.data != NULL && b.kernel.size >= 4) {
            const uint8_t *kdata = b.kernel.data;
            size_t klen = (size_t)b.kernel.size;
            int uw = bootimg_mtk_unwrap(kdata, klen, &kdata, &klen);
            int arch = 0, comp = 0;
            if (uw == 0)
                printf("[modern-boot]   kernel has MTK MKIMG header; "
                       "payload=%u\n", (unsigned)klen);
            else if (uw < 0)
                printf("[modern-boot]   invalid MTK MKIMG header\n");
            if (bootimg_probe_kernel(kdata, klen, &arch, &comp) == 0 &&
                (arch != BOOTIMG_ARCH_UNKNOWN || comp != BOOTIMG_COMP_NONE))
                printf("[modern-boot]   kernel payload: %s / %s\n",
                       bootimg_arch_name(arch), bootimg_comp_name(comp));
        }
        return 0;
    }
    if (memcmp(buf, VENDOR_BOOT_MAGIC, 8) == 0) {
        struct vendor_boot_info v;
        int ret = vendor_boot_parse(buf, len, &v);
        if (ret != 0) {
            printf("[modern-boot] invalid vendor_boot image: %s\n",
                   bootimg_error_string(ret));
            return -1;
        }
        print_vendor_info(&v, label ? label : "image");
        return 0;
    }
    {
        uint32_t total = 0;
        if (dtb_validate(buf, len, &total) == 0) {
            struct dtb_blob blobs[DTB_MAX_IMAGES];
            int n = dtb_scan_concat(buf, len, blobs, DTB_MAX_IMAGES);
            int i;
            printf("[modern-boot] %s: FDT blob size=%u, concatenated=%d\n",
                   label ? label : "image", total, n);
            for (i = 0; i < n; i++)
                printf("[modern-boot]   dtb[%d] off=%u size=%u\n", i,
                       blobs[i].offset, blobs[i].size);
            return 0;
        }
    }
    {
        struct dtbo_info d;
        if (dtbo_parse(buf, len, &d) == 0) {
            uint32_t i;
            printf("[modern-boot] %s: DTBO entries=%u total=%u\n",
                   label ? label : "image", d.entry_count, d.total_size);
            for (i = 0; i < d.entries_parsed; i++)
                printf("[modern-boot]   dtbo[%u] id=%u rev=%u off=%u size=%u\n",
                       i, d.entries[i].id, d.entries[i].rev,
                       d.entries[i].dt_offset, d.entries[i].dt_size);
            return 0;
        }
    }
    {
        struct avb_info a;
        if (avb_parse(buf, len, &a) == 0) {
            uint32_t i;
            printf("[modern-boot] %s: vbmeta v%u.%u algo=%u descriptors=%u\n",
                   label ? label : "image", a.required_major,
                   a.required_minor, a.algorithm_type, a.descriptor_count);
            for (i = 0; i < a.descriptor_count; i++)
                printf("[modern-boot]   desc[%u] %s size=%llu\n", i,
                       avb_descriptor_name(a.descriptors[i].tag),
                       (unsigned long long)a.descriptors[i].payload_size);
            return 0;
        }
    }
    return -1;
}

void modern_boot_fastboot_cmd(const char *arg, void *data, unsigned size)
{
    (void)arg;
    if (data == NULL || size == 0) {
        extern void fastboot_fail(const char *reason);
        fastboot_fail("no downloaded image");
        return;
    }
    if (modern_boot_inspect(data, size, "fastboot download") == 0) {
        extern void fastboot_okay(const char *info);
        fastboot_okay("bootinfo parsed");
    } else {
        extern void fastboot_fail(const char *reason);
        fastboot_fail("unrecognized image");
    }
}

static int read_partition(part_dev_t *dev, uint64_t offset, void *dst, size_t size)
{
#ifdef MTK_EMMC_SUPPORT
    return dev->read(dev, offset, (uchar *)dst, (int)size);
#else
    return dev->read(dev, (ulong)offset, (uchar *)dst, (int)size);
#endif
}

void modern_boot_partition_info(void)
{
    part_dev_t *dev = mt_part_get_device();
    uint8_t hdr[512];
    uint8_t *entries;
    uint32_t count, size;
    uint64_t lba;
    struct gpt_info *info;
    uint32_t i;

    if (dev == NULL) {
        printf("[modern-boot] no partition device\n");
        return;
    }
    if (read_partition(dev, 512, hdr, sizeof(hdr)) < 0 ||
        memcmp(hdr, "EFI PART", 8) != 0) {
        printf("[modern-boot] no GPT found (legacy PMT layout)\n");
        return;
    }
    count = hdr[80] | ((uint32_t)hdr[81] << 8) |
            ((uint32_t)hdr[82] << 16) | ((uint32_t)hdr[83] << 24);
    size = hdr[84] | ((uint32_t)hdr[85] << 8) |
           ((uint32_t)hdr[86] << 16) | ((uint32_t)hdr[87] << 24);
    lba = (uint64_t)hdr[72] | ((uint64_t)hdr[73] << 8) |
          ((uint64_t)hdr[74] << 16) | ((uint64_t)hdr[75] << 24) |
          ((uint64_t)hdr[76] << 32) | ((uint64_t)hdr[77] << 40) |
          ((uint64_t)hdr[78] << 48) | ((uint64_t)hdr[79] << 56);
    if (count == 0 || count > GPT_MAX_ENTRIES || size < 128 || size > 512)
        return;
    entries = (uint8_t *)malloc((size_t)count * size);
    if (entries == NULL)
        return;
    if (read_partition(dev, lba * 512, entries, (size_t)count * size) < 0) {
        free(entries);
        return;
    }
    info = (struct gpt_info *)malloc(sizeof(*info));
    if (info == NULL) {
        free(entries);
        return;
    }
    if (gpt_parse(hdr, sizeof(hdr), entries, (size_t)count * size, info) == 0) {
        printf("[modern-boot] GPT partitions=%u A/B=%d\n", info->entries_parsed,
               gpt_has_ab_slots(info));
        for (i = 0; i < info->entries_parsed; i++) {
            char slot = 0;
            gpt_entry_slot(&info->entries[i], &slot);
            printf("[modern-boot]   %-20s lba=%llu-%llu%s%c\n",
                   info->entries[i].name,
                   (unsigned long long)info->entries[i].first_lba,
                   (unsigned long long)info->entries[i].last_lba,
                   slot ? " slot=" : "", slot);
        }
    }
    free(info);
    free(entries);
}

void modern_boot_partition_cmd(const char *arg, void *data, unsigned size)
{
    (void)arg; (void)data; (void)size;
    modern_boot_partition_info();
    {
        extern void fastboot_okay(const char *info);
        fastboot_okay("partition info");
    }
}

#ifdef MODERN_BOOT_SUPPORT

int modern_boot_from_storage(const char *part_name)
{
    part_dev_t *dev;
    part_t *part;
    uint8_t header[4096];
    uint64_t part_off;
    uint64_t part_size;
    struct bootimg_info hdr;
    uint64_t kernel_off, ramdisk_off;
    uint64_t kernel_size, ramdisk_size;
    char cmdline[1024];
    int ret;

    dev = mt_part_get_device();
    if (dev == NULL)
        return 0;
    part = mt_part_get_partition((char *)part_name);
    if (part == NULL)
        return 0;
    part_off = (uint64_t)part->startblk * BLK_SIZE;
    part_size = (uint64_t)part->blknum * BLK_SIZE;
    if (part_size < 4096)
        return 0;
    if (read_partition(dev, part_off, header, sizeof(header)) < 0)
        return 0;

    if (memcmp(header, VENDOR_BOOT_MAGIC, 8) == 0) {
        struct vendor_boot_info v;
        if (vendor_boot_parse(header, sizeof(header), &v) == 0)
            print_vendor_info(&v, part_name);
        else
            printf("[modern-boot] vendor_boot parse failed\n");
        printf("[modern-boot] vendor_boot is parsed but not executed\n");
        return -1;
    }
    if (memcmp(header, BOOTIMG_MAGIC, 8) != 0)
        return 0; /* legacy MTK-wrapped image or unknown partition */

    ret = bootimg_parse_header(header, sizeof(header), part_size, &hdr);
    if (ret != 0) {
        printf("[modern-boot] boot header parse failed: %s\n",
               bootimg_error_string(ret));
        return -1;
    }
    print_boot_info(&hdr, part_name);

    if (hdr.header_version >= 3) {
        printf("[modern-boot] strategy: parse-only (v%u)\n",
               hdr.header_version);
        printf("[modern-boot] v3/v4 images are parse-only on this 32-bit "
               "MT6589 build; no ARM64 GKI execution is claimed\n");
        return -1;
    }
    printf("[modern-boot] strategy: legacy ATAG load (v%u)\n",
           hdr.header_version);

    if (hdr.kernel.size == 0 || hdr.ramdisk.size == 0) {
        printf("[modern-boot] kernel or ramdisk is empty\n");
        return -1;
    }

    kernel_off = hdr.kernel.offset;
    kernel_size = hdr.kernel.size;
    ramdisk_off = hdr.ramdisk.offset;
    ramdisk_size = hdr.ramdisk.size;

    /* MediaTek wraps KERNEL and ROOTFS in a 0x200-byte MKIMG header.  The
     * zImage/cpio begins after it.  Without this skip the kernel entry at
     * 0x80008000 executes the wrapper and faults. */
    {
        uint8_t mk[8];
        if (kernel_size >= 0x200 &&
            read_partition(dev, part_off + kernel_off, mk, sizeof(mk)) ==
            (int)sizeof(mk) &&
            mk[0] == 0x88 && mk[1] == 0x16 && mk[2] == 0x88 &&
            mk[3] == 0x58) {
            kernel_off += 0x200;
            kernel_size -= 0x200;
            printf("[modern-boot] kernel: MTK MKIMG header stripped\n");
        }
        if (ramdisk_size >= 0x200 &&
            read_partition(dev, part_off + ramdisk_off, mk, sizeof(mk)) ==
            (int)sizeof(mk) &&
            mk[0] == 0x88 && mk[1] == 0x16 && mk[2] == 0x88 &&
            mk[3] == 0x58) {
            ramdisk_off += 0x200;
            ramdisk_size -= 0x200;
            printf("[modern-boot] ramdisk: MTK MKIMG header stripped\n");
        }
    }

    {
        uint8_t kprobe[64];
        size_t probe_len = kernel_size < sizeof(kprobe) ?
                           (size_t)kernel_size : sizeof(kprobe);
        int arch = 0, comp = 0;
        ret = read_partition(dev, part_off + kernel_off, kprobe, probe_len);
        if (ret == (int)probe_len &&
            bootimg_probe_kernel(kprobe, probe_len, &arch, &comp) == 0) {
            printf("[modern-boot] kernel payload: %s / %s\n",
                   bootimg_arch_name(arch), bootimg_comp_name(comp));
            if (arch == BOOTIMG_ARCH_ARM64_IMAGE) {
                printf("[modern-boot] ARM64 kernel detected; MT6589 is "
                       "ARMv7 and cannot execute it\n");
                return -1;
            }
        }
    }
    if (kernel_size > (uint64_t)(0x80000000u - CFG_BOOTIMG_LOAD_ADDR) ||
        ramdisk_size > (uint64_t)(0x80000000u - CFG_RAMDISK_LOAD_ADDR)) {
        printf("[modern-boot] kernel/ramdisk does not fit at load address\n");
        return -1;
    }

    /* Stream the components directly from the partition.  Allocating the
     * whole BOOTIMG partition (6 MiB on this tablet) exceeded the LK heap. */
    ret = read_partition(dev, part_off + kernel_off,
                         (void *)CFG_BOOTIMG_LOAD_ADDR, kernel_size);
    if (ret != (int)kernel_size) {
        printf("[modern-boot] kernel read failed (%d)\n", ret);
        return -1;
    }
    {
        struct dtb_blob dtbs[DTB_MAX_IMAGES];
        int ndtb;
        g_boot_dtb = 0;
        ndtb = dtb_scan_concat((const void *)CFG_BOOTIMG_LOAD_ADDR,
                               (size_t)kernel_size, dtbs,
                               DTB_MAX_IMAGES);
        if (ndtb > 0) {
            g_boot_dtb = 1;
            printf("[modern-boot] appended DTB at offset %u size %u\n",
                   dtbs[0].offset, dtbs[0].size);
        }
    }
    ret = read_partition(dev, part_off + ramdisk_off,
                         (void *)CFG_RAMDISK_LOAD_ADDR, ramdisk_size);
    if (ret != (int)ramdisk_size) {
        printf("[modern-boot] ramdisk read failed (%d)\n", ret);
        return -1;
    }

    cmdline[0] = '\0';
    bootimg_cmdline_append(cmdline, sizeof(cmdline), g_CMDLINE);
    if (hdr.cmdline[0])
        bootimg_cmdline_append(cmdline, sizeof(cmdline), hdr.cmdline);

    /* Stock LK rewrites ttyMT3 to the UART selected by the preloader
     * (ttyMT0 on this tablet).  Without it the kernel would boot but its
     * console would be on the wrong UART and no kernel log would appear. */
    custom_port_in_kernel(g_boot_mode, cmdline);

    /* The MT6589 kernel selects the panel from lcm=, measures it with fps=
     * and needs lcm_type= to pick the DSI path.  Stock LK appends the same
     * three fields; without them the kernel can program the panel wrongly
     * even though LK displayed it correctly. */
    {
        char extra[128];
        sprintf(extra, "lcm=%1d-%s", DISP_IsLcmFound(),
                mt_disp_get_lcm_id());
        bootimg_cmdline_append(cmdline, sizeof(cmdline), extra);
        sprintf(extra, "fps=%1d", (int)mt_disp_get_lcd_time());
        bootimg_cmdline_append(cmdline, sizeof(cmdline), extra);
        sprintf(extra, "lcm_type=%1d", (int)mt_disp_get_lcd_type());
        bootimg_cmdline_append(cmdline, sizeof(cmdline), extra);
    }

    if (hdr.dtb.size)
        printf("[modern-boot] DTB present but the legacy ATAG handoff ignores it\n");

    printf("[modern-boot] booting raw v%u image: kernel=%u ramdisk=%u\n",
           hdr.header_version, (unsigned)kernel_size,
           (unsigned)ramdisk_size);
    boot_linux((void *)CFG_BOOTIMG_LOAD_ADDR, (unsigned *)CFG_BOOTARGS_ADDR,
               cmdline, board_machtype(),
               (void *)CFG_RAMDISK_LOAD_ADDR, (unsigned)ramdisk_size);
    return 1;
}
#endif
