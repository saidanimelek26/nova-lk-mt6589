#include <boot/dtb.h>

#include <libfdt.h>
#include <string.h>

#define FDT_MAGIC_BE 0xd00dfeedu

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

int dtb_validate(const void *data, size_t len, uint32_t *size_out)
{
    const struct fdt_header *h = (const struct fdt_header *)data;
    uint32_t total;
    uint32_t off, size;

    if (data == NULL || len < sizeof(struct fdt_header))
        return -1;
    if (((uintptr_t)data & 3u) != 0)
        return -9;
    if (be32((const uint8_t *)data) != FDT_MAGIC_BE)
        return -2;
    if (fdt_check_header(data) != 0)
        return -3;
    total = be32((const uint8_t *)&h->totalsize);
    if (total < sizeof(struct fdt_header) || total > len)
        return -4;

    off = be32((const uint8_t *)&h->off_dt_struct);
    size = be32((const uint8_t *)&h->size_dt_struct);
    if (off > total || size > total - off)
        return -5;
    off = be32((const uint8_t *)&h->off_dt_strings);
    size = be32((const uint8_t *)&h->size_dt_strings);
    if (off > total || size > total - off)
        return -6;
    off = be32((const uint8_t *)&h->off_mem_rsvmap);
    if (off > total || total - off < 16)
        return -7;
    if (be32((const uint8_t *)&h->version) < 16)
        return -8;
    if (size_out)
        *size_out = total;
    return 0;
}

int dtb_scan_concat(const void *buf, size_t len, struct dtb_blob *out,
                    uint32_t max_blobs)
{
    const uint8_t *p = (const uint8_t *)buf;
    size_t pos = 0;
    uint32_t count = 0;

    if (buf == NULL || out == NULL)
        return -1;
    while (pos + 4 <= len && count < max_blobs) {
        uint32_t total = 0;
        if (be32(p + pos) == FDT_MAGIC_BE) {
            if (dtb_validate(p + pos, len - pos, &total) == 0) {
                out[count].data = p + pos;
                out[count].size = total;
                out[count].offset = (uint32_t)pos;
                count++;
                pos += total;
                continue;
            }
        }
        pos++;
    }
    return (int)count;
}

static int string_list_contains(const char *list, uint32_t len,
                                const char *needle)
{
    uint32_t i = 0;
    size_t nlen = strlen(needle);
    while (i < len) {
        uint32_t start = i;
        while (i < len && list[i] != '\0')
            i++;
        if (i - start == nlen && memcmp(list + start, needle, nlen) == 0)
            return 1;
        i++;
    }
    return 0;
}

static int text_contains(const char *text, uint32_t len, const char *needle)
{
    size_t nlen = strlen(needle);
    uint32_t i;
    if (nlen == 0 || nlen > len)
        return 0;
    for (i = 0; i + nlen <= len; i++) {
        if (memcmp(text + i, needle, nlen) == 0)
            return 1;
    }
    return 0;
}

int dtb_compatible(const void *fdt, const char *compatible)
{
    int root;
    const char *prop;
    int len;
    if (fdt == NULL || compatible == NULL)
        return 0;
    root = fdt_path_offset(fdt, "/");
    if (root < 0)
        return 0;
    prop = (const char *)fdt_getprop(fdt, root, "compatible", &len);
    if (prop == NULL || len <= 0)
        return 0;
    return string_list_contains(prop, (uint32_t)len, compatible);
}

static int score_blob(const struct dtb_blob *blob, const char *board)
{
    const void *fdt = blob->data;
    int root;
    const char *prop;
    int len;
    int score = 0;

    root = fdt_path_offset(fdt, "/");
    if (root < 0)
        return 0;
    prop = (const char *)fdt_getprop(fdt, root, "compatible", &len);
    if (prop != NULL && len > 0) {
        if (string_list_contains(prop, (uint32_t)len, board))
            score = 100;
        else {
            /* Also accept a board token inside a compatible string. */
            uint32_t i = 0;
            while (i < (uint32_t)len) {
                uint32_t start = i;
                while (i < (uint32_t)len && prop[i] != '\0')
                    i++;
                if (text_contains(prop + start, i - start, board)) {
                    score = 80;
                    break;
                }
                i++;
            }
        }
    }
    if (score == 0) {
        prop = (const char *)fdt_getprop(fdt, root, "model", &len);
        if (prop != NULL && len > 0 && text_contains(prop, (uint32_t)len, board))
            score = 60;
    }
    return score;
}

int dtb_select(const struct dtb_blob *blobs, uint32_t count,
               const char *board, int allow_fallback, int *score_out)
{
    uint32_t i;
    int best = -1;
    int best_score = 0;
    int first_valid = -1;

    if (blobs == NULL || count == 0)
        return -1;
    for (i = 0; i < count; i++) {
        int s;
        if (dtb_validate(blobs[i].data, blobs[i].size, NULL) != 0)
            continue;
        if (first_valid < 0)
            first_valid = (int)i;
        s = board != NULL ? score_blob(&blobs[i], board) : 0;
        if (s > best_score) {
            best_score = s;
            best = (int)i;
        }
    }
    if (best < 0 && allow_fallback)
        best = first_valid;
    if (score_out)
        *score_out = best_score;
    return best;
}

int dtb_apply_overlay(const void *base, size_t base_len,
                      const void *overlay, size_t overlay_len,
                      void *out, size_t out_size,
                      void *scratch, size_t scratch_size)
{
    uint32_t total = 0;
    int ret;

    if (base == NULL || overlay == NULL || out == NULL ||
        scratch == NULL || out_size == 0 || scratch_size < overlay_len)
        return -1;
    if (dtb_validate(base, base_len, &total) != 0)
        return -2;
    if (dtb_validate(overlay, overlay_len, NULL) != 0)
        return -3;
    if (total > out_size)
        return -4;
    memcpy(out, base, total);
    memcpy(scratch, overlay, overlay_len);
    ret = fdt_open_into(out, out, (int)out_size);
    if (ret != 0)
        return -5;
    ret = fdt_overlay_apply(out, scratch);
    if (ret != 0)
        return -6;
    ret = fdt_pack(out);
    if (ret != 0)
        return -7;
    return fdt_totalsize(out);
}

int dtb_copy_to(void *dst, size_t dst_size, uint32_t alignment,
                const void *src, size_t src_len)
{
    uint32_t total = 0;
    if (dst == NULL || src == NULL)
        return -1;
    if (alignment == 0 || (alignment & (alignment - 1)) != 0)
        return -2;
    if (((uintptr_t)dst & (alignment - 1)) != 0)
        return -3;
    if (dtb_validate(src, src_len, &total) != 0)
        return -4;
    if (total > dst_size)
        return -5;
    memcpy(dst, src, total);
    return (int)total;
}
