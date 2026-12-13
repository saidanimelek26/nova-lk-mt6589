#ifndef APP_MT_BOOT_MODERN_BOOT_H
#define APP_MT_BOOT_MODERN_BOOT_H

#include <stddef.h>

/* Parse and print a boot/vendor_boot/DTB/DTBO/vbmeta buffer.  Returns 0 when
 * the buffer was recognized, negative otherwise. */
int modern_boot_inspect(const void *buf, size_t len, const char *label);

/* Fastboot "oem bootinfo" handler; inspects the last downloaded buffer. */
void modern_boot_fastboot_cmd(const char *arg, void *data, unsigned size);

/* Print GPT partition information when the device uses GPT. */
void modern_boot_partition_info(void);
void modern_boot_partition_cmd(const char *arg, void *data, unsigned size);

#ifdef MODERN_BOOT_SUPPORT
/* Try to boot a raw Android boot image from a partition.
 * Returns 0 when the partition is not a raw image (use the legacy path),
 *         1 when the image was handled,
 *        -1 when the image is recognized but cannot be executed. */
int modern_boot_from_storage(const char *part_name);
#endif

#endif
