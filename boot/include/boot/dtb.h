#ifndef BOOT_DTB_H
#define BOOT_DTB_H

#include <stddef.h>
#include <stdint.h>

#define DTB_MAX_IMAGES 16

struct dtb_blob {
    const void *data;
    uint32_t size;
    uint32_t offset;
};

/* Validate one FDT blob.  On success *size_out is the FDT totalsize. */
int dtb_validate(const void *data, size_t len, uint32_t *size_out);

/* Scan a buffer containing one or more concatenated DTBs.  Returns the number
 * of valid blobs found, or a negative error. */
int dtb_scan_concat(const void *buf, size_t len, struct dtb_blob *out,
                    uint32_t max_blobs);

/* Select a DTB by compatible/model string.  Returns the selected index, or
 * -1 when no blob matches and allow_fallback is zero. */
int dtb_select(const struct dtb_blob *blobs, uint32_t count,
               const char *board, int allow_fallback, int *score_out);

/* Return 1 if the root compatible list contains the given string. */
int dtb_compatible(const void *fdt, const char *compatible);

/* Apply an FDT overlay.  The result is packed into out.  scratch is used for
 * a writable copy of the overlay (libfdt may modify it).  Returns the resulting
 * FDT size, or a negative error. */
int dtb_apply_overlay(const void *base, size_t base_len,
                      const void *overlay, size_t overlay_len,
                      void *out, size_t out_size,
                      void *scratch, size_t scratch_size);

/* Copy a validated DTB to a physical destination with alignment/bounds checks. */
int dtb_copy_to(void *dst, size_t dst_size, uint32_t alignment,
                const void *src, size_t src_len);

#endif
