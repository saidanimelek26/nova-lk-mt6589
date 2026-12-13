#include <boot/bootconfig.h>

#include <string.h>

uint32_t bootconfig_checksum(const void *buf, size_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint32_t sum = 0;
    size_t i;
    for (i = 0; i < len; i++)
        sum += p[i];
    return sum;
}

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static void trim(const char **start, uint32_t *len)
{
    const char *s = *start;
    uint32_t n = *len;
    while (n != 0 && is_space(*s)) {
        s++;
        n--;
    }
    while (n != 0 && is_space(s[n - 1]))
        n--;
    *start = s;
    *len = n;
}

int bootconfig_parse(const void *buf, size_t len, int has_trailer,
                     struct bootconfig_info *out)
{
    const char *p = (const char *)buf;
    size_t text_len = len;
    uint32_t i;

    if (buf == NULL || out == NULL)
        return -1;
    memset(out, 0, sizeof(*out));
    out->has_trailer = has_trailer;

    if (has_trailer) {
        const uint8_t *t;
        if (len < BOOTCONFIG_TRAILER_SIZE)
            return -2;
        t = (const uint8_t *)buf + len - BOOTCONFIG_TRAILER_SIZE;
        if (memcmp(t + 8, BOOTCONFIG_MAGIC, BOOTCONFIG_MAGIC_SIZE) != 0)
            return -3;
        out->text_size = (uint32_t)t[0] | ((uint32_t)t[1] << 8) |
                         ((uint32_t)t[2] << 16) | ((uint32_t)t[3] << 24);
        out->checksum = (uint32_t)t[4] | ((uint32_t)t[5] << 8) |
                        ((uint32_t)t[6] << 16) | ((uint32_t)t[7] << 24);
        if (out->text_size > len - BOOTCONFIG_TRAILER_SIZE)
            return -4;
        text_len = out->text_size;
        if (bootconfig_checksum(buf, text_len) != out->checksum)
            return -5;
    } else {
        out->text_size = (uint32_t)len;
    }

    while (text_len != 0 && p[text_len - 1] == '\0')
        text_len--;

    i = 0;
    {
        size_t pos = 0;
        while (pos < text_len && i < BOOTCONFIG_MAX_PARAMS) {
            const char *line = p + pos;
            size_t line_len = 0;
            const char *eq;
            const char *key;
            const char *val;
            uint32_t key_len, val_len;

            while (pos + line_len < text_len && line[line_len] != '\n')
                line_len++;
            pos += line_len;
            if (pos < text_len && p[pos] == '\n')
                pos++;

            if (line_len == 0 || line[0] == '#')
                continue;
            eq = memchr(line, '=', line_len);
            if (eq == NULL)
                continue;
            key = line;
            key_len = (uint32_t)(eq - line);
            val = eq + 1;
            val_len = (uint32_t)(line + line_len - val);
            trim(&key, &key_len);
            trim(&val, &val_len);
            if (key_len == 0)
                continue;
            if (val_len >= 2 && val[0] == '"' && val[val_len - 1] == '"') {
                val++;
                val_len -= 2;
            }
            out->params[i].key = key;
            out->params[i].key_len = key_len;
            out->params[i].value = val;
            out->params[i].value_len = val_len;
            i++;
        }
    }
    out->count = i;
    return 0;
}

const struct bootconfig_param *bootconfig_find(const struct bootconfig_info *info,
                                               const char *key)
{
    uint32_t i;
    size_t key_len;
    if (info == NULL || key == NULL)
        return NULL;
    key_len = strlen(key);
    for (i = 0; i < info->count; i++) {
        if (info->params[i].key_len == key_len &&
            memcmp(info->params[i].key, key, key_len) == 0)
            return &info->params[i];
    }
    return NULL;
}
